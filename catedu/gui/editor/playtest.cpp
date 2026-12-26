#include "playtest.hpp"
#include "catedu/genobj/player.hpp"
#include "catedu/scene/flight.hpp"
#include "catedu/core/storage/table.hpp"
#include "catedu/genobj/balance.hpp"
#include "catedu/genobj/chalk.hpp"
#include "catedu/genobj/molecules.hpp"
#include "catedu/genobj/peas.hpp"
#include "catedu/genobj/potion.hpp"
#include "catedu/genobj/prop.hpp"
#include "catedu/gui/transition/transition.hpp"
#include "catedu/scene/navigation.hpp"
#include "catedu/scene/physics.hpp"
#include "catedu/scene/room.hpp"
#include "catedu/sys/input.hpp"
#include "catedu/ui/widgets.hpp"
#include "catedu/ui/rendering/make_brush.hpp"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>
#include <algorithm>

// The simulation's speeds are per step, so it runs at a fixed rate no matter
// how fast the screen refreshes.
#define STEPS_PER_SECOND 60
// After a long stall the simulation slows down instead of catching up.
#define MAX_STEPS_PER_FRAME 6
// How long an in-game day takes
#define DAY_LENGTH_MINUTES 10
// How long a globe spins before the camera moves to the continent it picked
#define SURPRISE_SECONDS 2.5f

int show_say(UiPass &user, const char *msg)
{
    const char *btns[] = {"Next", NULL};
    switch (msgbox(user, "Dialog", msg, MsgBoxType::Info, btns, true))
    {
    case 0:
        return 0;
        break;
    }
    return -1;
}

int show_yesno(UiPass &user, const char *msg)
{
    const char *btns[] = {"Yes", "No", NULL};
    switch (msgbox(user, "Dialog", msg, MsgBoxType::Info, btns, true))
    {
    case 0:
        return 0;
        break;
    case 1:
        return 1;
        break;
    }
    return -1;
}

// Characters collide as a square this wide, which is a bit less than a tile so
// that they fit through gaps of one tile.
#define CHARACTER_SIZE 0.8f
// Characters give up on a path when the next point takes longer than this.
#define STUCK_SECONDS 1.5f
// Tiles in a step of 1/60 of a second
#define FLIGHT_SPEED 0.28f
#define CLIMB_SPEED 0.09f
#define STAR_REACH 1.5f
// People this close to the player join in when they dance, in tiles.
#define DANCE_DISTANCE 6.0f

// The square around the middle of an object
static Rect square_around(const Object &object, float size)
{
    return {object.x - size / 2, object.y - size / 2, size, size};
}

PhysicsWorld create_bodies(Place *parent, Place &place, TableId &player, Table<PlaytestNpc> &npcs)
{
    PhysicsWorld physics = {};
    player = NULL_ID;
    for (auto &obj : iter(place.objects))
    {
        // Everyone starts out facing the camera.
        obj.motion = {};
        obj.motion.heading = obj.motion.facing = place.interior ? 0 : 180.0f;

        switch (obj.type)
        {
        case Object::Type::wall: {
            PhysicsBody body = {};
            // The model of a wall isn't centered.
            body.area = {obj.x, obj.y, 1, 1};
            body.solid = true;
            body.dynamic = false;

            physics.bodies.allocate(body);
        }
        break;
        case Object::Type::tree: {
            PhysicsBody body = {};
            body.area = square_around(obj, 1.5f);
            body.solid = true;
            body.dynamic = false;

            physics.bodies.allocate(body);
        }
        break;
        case Object::Type::water: {
            int tx = (int)floorf(obj.x);
            int ty = (int)floorf(obj.y);
            bool covered = place.get_object_at(tx, ty, Object::Type::bridge) != nullptr ||
                           place.get_object_at(tx, ty, Object::Type::road) != nullptr;
            if (!covered)
            {
                PhysicsBody body = {};
                body.area = square_around(obj, 1);
                body.solid = true;
                body.dynamic = false;

                physics.bodies.allocate(body);
            }
        }
        break;
        case Object::Type::castle:
        case Object::Type::building: {
            PhysicsBody body = {};
            body.area = {obj.x - 4, obj.y - 4, 8, 8};
            body.solid = true;
            body.dynamic = false;

            physics.bodies.allocate(body);

            PhysicsBody door = {};
            door.area = {obj.x - 0.5f, obj.y - 4.1f, 1, 1};
            door.solid = false;
            door.dynamic = false;
            door.userdata = obj.place;

            physics.bodies.allocate(door);
        }
        break;
        case Object::Type::animal:
        case Object::Type::npc: {
            PhysicsBody body = {};
            body.area = square_around(obj, CHARACTER_SIZE);
            body.solid = true;
            body.dynamic = true; // NPCs are dynamic now

            TableId id = physics.bodies.allocate(body);
            PlaytestNpc npc = {id, {0, 0}, 0.0f, &obj};
            npcs.allocate(npc);
        }
        break;
        case Object::Type::player: {
            PhysicsBody body = {};
            body.area = square_around(obj, CHARACTER_SIZE);
            body.solid = true;
            body.dynamic = true;

            player = physics.bodies.allocate(body);
        }
        break;
        case Object::Type::prop: {
            // Props without a model are drawn as a box.
            const PropModel *model = find_prop_model(obj.id);
            Rect footprint =
                model ? model->footprint : Rect{-0.4f, -0.4f, 0.8f, 0.8f};
            if (footprint.siz.x > 0)
            {
                PhysicsBody body = {};
                body.area = {Vector2{obj.x, obj.y} + footprint.pos,
                             footprint.siz};
                body.solid = true;

                physics.bodies.allocate(body);
            }
        }
        break;
        default:
            break;
        }
    }

    if (place.interior)
    {
        PhysicsBody door = {};
        door.area = {-1, -11, 2, 1};
        door.solid = false;
        door.dynamic = false;
        door.userdata = parent;

        physics.bodies.allocate(door);
    }

    return physics;
}

Playtest Playtest::create(World world)
{
    TableId player = {};
    Table<PlaytestNpc> npcs = {};
    for (auto &obj : iter(world.first->objects)) {
        if ((obj.type == Object::Type::building || obj.type == Object::Type::castle) && obj.place == nullptr) {
            obj.place = world.places.alloc();
            *obj.place = Place::create();
            obj.place->interior = true;

            build_room(obj.place, obj.floors);
            furnish_room(obj.place, obj.floors, obj.id);
        }
    }

    PhysicsWorld physics = create_bodies(nullptr, *world.first, player, npcs);

    Playtest playtest = {player, 0.0f, npcs, physics, world, nullptr, world.script->root, nullptr, {}};
    playtest.find_blocked_points();
    return playtest;
}

void Playtest::destroy()
{
    npcs.deinit();
    physics.bodies.deinit();
    world.destroy();
}

int Playtest::advance_clock(double frame_duration)
{
    this->due_steps = std::min(
        this->due_steps + (float)(frame_duration * STEPS_PER_SECOND),
        (float)MAX_STEPS_PER_FRAME);
    int steps = (int)this->due_steps;
    this->due_steps -= steps;

    advance_time(steps * 24.0f / (DAY_LENGTH_MINUTES * 60.0f * STEPS_PER_SECOND));

    return steps;
}

void Playtest::advance_time(float hours)
{
    for (auto &place : iter(this->world.places))
    {
        for (auto &object : iter(place.objects))
        {
            object.growth.advance(hours, this->world.time_of_day);
        }
    }

    this->world.time_of_day += hours;
    // The next marble falls the next day.
    if (this->world.time_of_day >= 12) this->marble_caught = false;
    if (this->world.time_of_day >= 24.0f) this->world.time_of_day -= 24.0f;
}

void Playtest::simulate(Input &input, GuiTransition &transition, int steps)
{
    this->enter_pending |= input.k[SAPP_KEYCODE_ENTER].pressed ||
                           input.k[SAPP_KEYCODE_E].pressed;
    this->jump_pending |= input.k[SAPP_KEYCODE_SPACE].pressed;
    this->dance_pending |= input.k[SAPP_KEYCODE_F].pressed;

    for (int i = 0; i < steps && !this->current && !closeup_object(); i++)
    {
        step(input, transition);
        this->enter_pending = false;
        this->jump_pending = false;
        this->dance_pending = false;
    }
}

void Playtest::step(Input &input, GuiTransition &transition)
{
    bool enter = this->enter_pending;
    Vector2 movement = {0, 0};

    if (input.k[SAPP_KEYCODE_UP].held || input.k[SAPP_KEYCODE_W].held)
        movement.y += 1;
    if (input.k[SAPP_KEYCODE_DOWN].held || input.k[SAPP_KEYCODE_S].held)
        movement.y -= 1;
    if (input.k[SAPP_KEYCODE_LEFT].held || input.k[SAPP_KEYCODE_A].held)
        movement.x -= 1;
    if (input.k[SAPP_KEYCODE_RIGHT].held || input.k[SAPP_KEYCODE_D].held)
        movement.x += 1;

    if (this->flying)
    {
        if (enter && !this->landing)
        {
            this->landing = can_land();
        }
        bool down = input.k[SAPP_KEYCODE_LEFT_SHIFT].held ||
                    input.k[SAPP_KEYCODE_RIGHT_SHIFT].held ||
                    input.k[SAPP_KEYCODE_C].held;
        if (vector2_length(movement) > 0)
        {
            movement = vector2_normalize(movement);
        }
        fly(movement, (float)input.k[SAPP_KEYCODE_SPACE].held - (float)down);
        // The rest is for somebody who walks.
        movement = {0, 0};
        enter = false;
        this->jump_pending = this->dance_pending = false;
    }

    if (this->jump_pending && player_vz == 0.0f) {
        player_vz = 0.2f;
    }

    // Diagonal steps are as long as straight ones.
    if (vector2_length(movement) > 0)
    {
        movement = vector2_normalize(movement);
    }
    movement *= 0.2f;

    if (world.current->interior)
    {
        movement *= -1.0f;
    }

    PhysicsBody &player = physics.bodies.get_assert(this->player);
    Vector2 player_pos = rect_center(player.area);
    Object *under = world.current->get_object_at((int)floorf(player_pos.x), (int)floorf(player_pos.y));
    if (under && under->type == Object::Type::road)
    {
        movement *= 1.25f;
    }
    else if (under && under->type == Object::Type::high_grass)
    {
        movement *= 0.6f;
    }
    // Dancers face the camera, which looks the other way inside.
    Vector2 to_camera = {0, world.current->interior ? 1.0f : -1.0f};
    Object *player_object = nullptr;
    for (auto &obj : iter(world.current->objects))
    {
        if (obj.type == Object::Type::player)
        {
            player_object = &obj;
            if (this->flying)
            {
                break;
            }
            obj.motion.moved = movement;

            if (vector2_length(movement) > 0 || player_vz != 0 || enter)
            {
                obj.motion.dancing = false;
            }
            else if (this->dance_pending)
            {
                obj.motion.dancing = !obj.motion.dancing;
                if (obj.motion.dancing)
                {
                    obj.motion.face(to_camera);
                }
            }
        }
    }
    player.area.pos.x += movement.x;
    player.area.pos.y += movement.y;

    std::vector<Object*> items_to_remove;
    for (auto &obj : iter(world.current->objects))
    {
        if (obj.type == Object::Type::item)
        {
            Rect area = square_around(obj, 1);
            if (rect_vs_rect(player.area, area) &&
                (!player_object || player_object->z < 1.5f))
            {
                if (obj.id[0] != '\0')
                {
                    world.player_inventory.add_item(obj.id, "Collected quest item.", 1);
                }
                else
                {
                    world.player_inventory.add_item("Found Item", "Picked up from the ground.", 1);
                }
                items_to_remove.push_back(&obj);
            }
        }
    }
    for (auto obj : items_to_remove) {
        world.current->objects.free(obj);
    }

    for (auto [id, npc] : iter(this->npcs))
    {
        PhysicsBody &b = physics.bodies.get_assert(npc.body);
        Vector2 pos = rect_center(b.area);

        // They stop what they were doing, and go on with it after the dance.
        CharacterMotion &motion = npc.obj->motion;
        bool joins = player_object && player_object->motion.dancing &&
                     npc.obj->type == Object::Type::npc &&
                     vector2_length(pos - player_pos) < DANCE_DISTANCE;
        if (joins && !motion.dancing)
        {
            motion.face(to_camera);
            if (motion.dance == 0)
            {
                motion.beat = player_object->motion.beat;
            }
        }
        motion.dancing = joins;
        if (joins)
        {
            continue;
        }

        if (npc.path_index >= npc.path_count) {
            if (npc.state == NpcState::going_to_work) {
                npc.state = NpcState::working;
                npc.timer = 5.0f; // Work for 5 seconds
            }
            
            if (npc.state == NpcState::working) {
                npc.timer -= 1.0f / STEPS_PER_SECOND;
                if (npc.timer <= 0) {
                    // Finished working, drop a coin!
                    Object item = {};
                    item.type = Object::Type::item;
                    item.x = pos.x + (rand() % 3 - 1) * 0.5f;
                    item.y = pos.y + (rand() % 3 - 1) * 0.5f;
                    world.current->objects.alloc(item);
                    
                    npc.state = NpcState::wandering;
                    npc.timer = 2.0f;
                }
            } else if (npc.state == NpcState::wandering) {
                npc.timer -= 1.0f / STEPS_PER_SECOND;
                if (npc.timer <= 0) {
                    bool is_day = world.time_of_day >= 8.0f && world.time_of_day <= 18.0f;
                    
                    // Decide what to do: If day: 60% chance to work, 40% to wander
                    if (is_day && npc.obj->type == Object::Type::npc && rand() % 10 < 6) {
                        Object* target_building = nullptr;
                        for (auto& obj : iter(world.current->objects)) {
                            if (obj.type == Object::Type::building) {
                                target_building = &obj;
                                if (rand() % 3 == 0) break; // Pick random building
                            }
                        }
                        
                        if (target_building) {
                            Vector2i start = {(int)roundf(pos.x), (int)roundf(pos.y)};
                            // Pathfind to tile just outside the door
                            Vector2i end = {(int)roundf(target_building->x), (int)roundf(target_building->y - 5)}; 
                            
                            std::vector<Vector2i> path = find_path([&](Vector2i point) { return can_stand(point); }, start, end);
                            if (!path.empty()) {
                                npc.path_count = std::min((int)path.size(), 32);
                                npc.path_index = 0;
                                for (int i = 0; i < npc.path_count; i++) {
                                    npc.path[i] = path[i];
                                }
                                npc.state = NpcState::going_to_work;
                            } else {
                                npc.timer = 1.0f;
                            }
                        } else {
                            npc.timer = 1.0f;
                        }
                    } else {
                        // Wander
                        npc.timer = 2.0f + (rand() % 100) / 50.0f;
                        Vector2i start = {(int)roundf(pos.x), (int)roundf(pos.y)};
                        Vector2i end = {start.x + (rand() % 11 - 5), start.y + (rand() % 11 - 5)};
                        
                        if (can_stand(end)) {
                            std::vector<Vector2i> path = find_path([&](Vector2i point) { return can_stand(point); }, start, end);
                            npc.path_count = std::min((int)path.size(), 32);
                            npc.path_index = 0;
                            for (int i = 0; i < npc.path_count; i++) {
                                npc.path[i] = path[i];
                            }
                        }
                    }
                }
            }
        } else {
            // Move towards current path node
            Vector2 target = {(float)npc.path[npc.path_index].x, (float)npc.path[npc.path_index].y};
            Vector2 diff = {target.x - pos.x, target.y - pos.y};
            float dist = vector2_length(diff);
            
            npc.walking_time += 1.0f / STEPS_PER_SECOND;
            if (dist < 0.1f) {
                npc.path_index++;
                npc.walking_time = 0;
            } else if (npc.walking_time > STUCK_SECONDS) {
                // Somebody is in the way, so go elsewhere.
                npc.path_count = npc.path_index = 0;
                npc.walking_time = 0;
                npc.state = NpcState::wandering;
                npc.timer = 1.0f;
            } else {
                Vector2 move = vector2_normalize(diff) * 0.05f;
                npc.obj->motion.moved = move;
                b.area.pos.x += move.x;
                b.area.pos.y += move.y;
            }
        }
    }

    PhysicsManifolds manifolds = physics.detect_collisions();
    physics.resolve_physics(manifolds);
    for (auto [id, manifold] : iter(manifolds.manifolds))
    {
        PhysicsBody &b = physics.bodies.get_assert(manifold.second);

        if (manifold.first == this->player && b.userdata)
        {
            if (enter)
            {
                void *userdata = b.userdata;
                switch_target = (Place *)userdata;
                transition.begin();
                break;
            }
        }
    }
    manifolds.manifolds.deinit();

    player = physics.bodies.get_assert(this->player);

    if (enter && !switch_target) {
        Object* closest_interactable = find_interactable();
        
        if (closest_interactable) {
            if (closest_interactable->type == Object::Type::tree) {
                world.player_inventory.add_item("Wood", "Chopped from a tree.", 1);
            } else if (closest_interactable->type == Object::Type::building) {
                if (world.player_inventory.remove_item("Wood", 1)) {
                    world.player_inventory.add_item("Coin", "Earned from work.", 5);
                }
            } else if (closest_interactable->type == Object::Type::prop) {
                if (strcmp(closest_interactable->id, "broomstick") == 0 &&
                    !world.current->interior)
                    take_off(closest_interactable);
                else if (const char *fact = catches_marble(closest_interactable)
                                           ? "You caught the marble! The clock drops one every day at 11, the hour when the bells of Brno ring noon."
                                           : prop_fact(closest_interactable->id))
                {
                    this->interaction_node = {};
                    this->interaction_node.type = ScriptNode::Type::say;
                    snprintf(this->interaction_node.say,
                             sizeof(this->interaction_node.say), "%s", fact);
                    this->current = &this->interaction_node;
                }
                else if (strcmp(closest_interactable->id, "blackboard") == 0)
                    look_at_board(closest_interactable);
                else if (strcmp(closest_interactable->id, "globe") == 0)
                    look_at_globe(closest_interactable);
                else if (strcmp(closest_interactable->id, "seed_bed") == 0)
                    look_at_bed(closest_interactable);
                else
                    look_at_puzzle(closest_interactable);
            } else if (closest_interactable->type == Object::Type::npc) {
                Vector2 to_npc = Vector2{closest_interactable->x,
                                         closest_interactable->y} -
                                 rect_center(player.area);
                closest_interactable->motion.moved = {0, 0};
                closest_interactable->motion.face(-to_npc);
                if (player_object)
                {
                    player_object->motion.moved = {0, 0};
                    player_object->motion.face(to_npc);
                }

                this->interaction_node = {};
                this->interaction_node.type = ScriptNode::Type::say;
                
                const char *id = closest_interactable->id;
                if (id[0] != '\0') {
                    if (const char *line = npc_line(id))
                        snprintf(this->interaction_node.say, sizeof(this->interaction_node.say),
                                 "%s: %s", id, line);
                    else
                        snprintf(this->interaction_node.say, sizeof(this->interaction_node.say),
                                 "%s: Hello traveler! Explore the buildings to learn more.", id);

                    if (strcmp(id, "Headmistress") == 0)
                        wear_wizard_hat();
                } else {
                    // Random NPC dialogues
                    int r = rand() % 3;
                    if (r == 0) strcpy(this->interaction_node.say, "Villager: Hello! Nice weather we're having.");
                    else if (r == 1) strcpy(this->interaction_node.say, "Villager: I love this town. It's so peaceful.");
                    else strcpy(this->interaction_node.say, "Villager: Have you seen the Mayor? They look busy.");
                }
                
                this->current = &this->interaction_node;
            }
        }
    }

    for (auto &obj : iter(world.current->objects))
    {
        if (obj.type == Object::Type::player)
        {
            Vector2 pos = rect_center(player.area);
            obj.x = pos.x;
            obj.y = pos.y;
            if (this->flying)
            {
                continue;
            }
            obj.z += player_vz;
            player_vz -= 0.015f; // gravity
            if (obj.z <= 0.0f) {
                obj.z = 0.0f;
                player_vz = 0.0f;
            }
        }
    }

    for (auto [id, npc] : iter(this->npcs))
    {
        PhysicsBody &b = physics.bodies.get_assert(npc.body);
        Vector2 pos = rect_center(b.area);
        npc.obj->x = pos.x;
        npc.obj->y = pos.y;
    }

    animate_characters();
}

void Playtest::animate_characters()
{
    for (auto &obj : iter(world.current->objects))
    {
        if (obj.type == Object::Type::player ||
            obj.type == Object::Type::npc || obj.type == Object::Type::animal)
        {
            obj.motion.advance();
        }
    }
}

void Playtest::find_blocked_points()
{
    blocked.clear();
    for (auto [id, body] : iter(physics.bodies))
    {
        if (!body.solid || body.dynamic)
        {
            continue;
        }

        // The points where a character's square would overlap the body
        Vector2 margin = {CHARACTER_SIZE / 2, CHARACTER_SIZE / 2};
        Vector2 low = body.area.pos - margin;
        Vector2 high = body.area.pos + body.area.siz + margin;
        for (int y = (int)floorf(low.y) + 1; y < high.y; y++)
        {
            for (int x = (int)floorf(low.x) + 1; x < high.x; x++)
            {
                blocked.insert({x, y});
            }
        }
    }
}

bool Playtest::can_stand(Vector2i point)
{
    return blocked.count({point.x, point.y}) == 0;
}

const char *npc_line(const char *id)
{
    static const char *const LINES[][2] = {
        {"Mayor", "Welcome to the Old Town Hall! See the crooked spire over the door? They say its maker, Anton Pilgram, bent it because the city didn't pay him enough."},
        {"Engineer", "Gears trade speed for torque! A 2:1 gear ratio doubles your turning force."},
        {"Botanist", "Trees by a river clean the water that runs into it. Their roots hold on to the soil, so the river stays clear!"},
        {"Librarian", "Our tram is called the šalina. They say the word comes from the German for electric line: elektrische Linie. Say it fast!"},
        {"Teacher", "The globe leans because Earth's axis is tilted. That tilt gives us seasons! Give it a spin, then try the blackboard, the balance and the molecule board."},
        {"Priest", "Do you hear the bells? A big bell vibrates slowly, so it rings low. A small one vibrates fast, so it rings high!"},
        {"Abbot", "Gregor Mendel lived in an abbey in Brno. He grew thousands of pea plants, and found out how parents pass on traits like the color of a flower. Try it with the peas!"},
        {"Gardener", "Which part of a plant do we eat? Of some it's the root, of others the leaves or the fruit. Look at the beds to find out, then plant something yourself in the empty ones!"},
        {"Headmistress", "Good magic starts with a question. Here's your wizard hat! Now find out why Earth has seasons: the globe leans, and so does our planet."},
        {"Potion Master", "Red cabbage juice is a real color-changing potion! Lemon juice is an acid and turns it pink. Baking soda is a base and turns it blue-green. Try it at home with a grown-up!"},
        {"Clockmaker", "A pendulum clock ticks by swinging. A longer pendulum swings slower, no matter how heavy it is. Try it with a string and a spoon!"},
        {"Eliška", "I tried to make my broom float with magnets. Two north poles push each other away! In some countries whole trains float like that."},
        {"Vojta", "I'm late for magic class! Špilberk was a castle, then a fortress, and then a feared prison. I like it better as a school."},
    };
    for (auto &line : LINES)
    {
        if (strcmp(line[0], id) == 0)
        {
            return line[1];
        }
    }
    return nullptr;
}

bool Playtest::catches_marble(const Object *clock)
{
    bool falling = world.time_of_day >= 11 && world.time_of_day < 12;
    if (strcmp(clock->id, "brno_clock") != 0 || !falling || marble_caught)
    {
        return false;
    }
    marble_caught = true;
    world.player_inventory.add_item("Glass Marble", "Dropped by the clock in Brno.", 1);
    return true;
}

Object *Playtest::player_object()
{
    for (auto &object : iter(world.current->objects))
    {
        if (object.type == Object::Type::player)
        {
            return &object;
        }
    }
    return nullptr;
}

void Playtest::take_off(Object *broom)
{
    world.current->objects.free(broom);
    this->flying = true;
    this->landing = false;
    this->player_vz = 0;
    Object *player = player_object();
    player->motion.dancing = false;
    player->motion.dance = player->motion.beat = 0;
    player->motion.riding = true;

    this->interaction_node = {};
    this->interaction_node.type = ScriptNode::Type::say;
    snprintf(this->interaction_node.say, sizeof(this->interaction_node.say),
             "Hold on! Space takes you up, and Shift or C takes you down. Fly over "
             "the roofs, and catch the stars above the town. Press E to land.");
    this->current = &this->interaction_node;
}

bool Playtest::can_land()
{
    Rect area = physics.bodies.get_assert(this->player).area;
    if (height_under(*world.current, rect_center(area)) > 0)
    {
        return false;
    }
    for (auto [id, body] : iter(physics.bodies))
    {
        if (id != this->player && body.solid && rect_vs_rect(area, body.area))
        {
            return false;
        }
    }
    return true;
}

void Playtest::fly(Vector2 movement, float rise)
{
    Object *object = player_object();
    PhysicsBody &body = physics.bodies.get_assert(this->player);
    Vector2 start = rect_center(body.area);

    if (this->landing)
    {
        // Somebody may have walked there in the meantime.
        this->landing = can_land();
        movement = {0, 0};
        rise = -1;
    }

    // Slides along walls that are higher than the player.
    Vector2 position = start;
    float under = height_under(*world.current, position);
    for (Vector2 part : {Vector2{movement.x, 0}, Vector2{0, movement.y}})
    {
        Vector2 next = position + part * FLIGHT_SPEED;
        next.x = clamp(next.x, -FLIGHT_REACH, FLIGHT_REACH);
        next.y = clamp(next.y, -FLIGHT_REACH, FLIGHT_REACH);
        float height = height_under(*world.current, next);
        if (height <= object->z || height <= under)
        {
            position = next;
            under = height;
        }
    }
    body.area.pos += position - start;
    object->motion.moved = position - start;

    float lowest = this->landing ? 0 : fmaxf(under + 0.1f, FLIGHT_FLOOR);
    object->z = fminf(fmaxf(object->z + rise * CLIMB_SPEED, lowest),
                      FLIGHT_CEILING);
    object->motion.height_above = object->z - under;
    // Up in the air, there's nobody to bump into.
    body.solid = object->z < 1;

    if (this->landing && object->z <= 0)
    {
        this->flying = this->landing = false;
        body.solid = true;
        object->motion.riding = false;
        Object broom = {Object::Type::prop, 0, position.x, position.y + 0.6f};
        strcpy(broom.id, "broomstick");
        world.current->objects.alloc(broom);
        return;
    }

    int left = 0;
    Object *caught = nullptr;
    for (auto &star : iter(world.current->objects))
    {
        if (star.type != Object::Type::prop || strcmp(star.id, STAR_ID) != 0)
        {
            continue;
        }
        left++;
        // From the middle of the player to that of the star
        Vector3 distance = {star.x - position.x, star.z + 0.5f - (object->z + 1),
                            star.y - position.y};
        if (vector3_length(distance) < STAR_REACH)
        {
            caught = &star;
        }
    }
    if (caught)
    {
        this->interaction_node = {};
        this->interaction_node.type = ScriptNode::Type::say;
        snprintf(this->interaction_node.say, sizeof(this->interaction_node.say),
                 "%s%s", star_fact(*world.current, *caught),
                 left == 1 ? " That was the last star. You're a real pilot!" : "");
        this->current = &this->interaction_node;
        world.player_inventory.add_item("Star", "Caught in the air.", 1);
        world.current->objects.free(caught);
    }
}

void Playtest::wear_wizard_hat()
{
    // Every place has a player of its own.
    for (auto &place : iter(world.places))
    {
        for (auto &object : iter(place.objects))
        {
            if (object.type == Object::Type::player)
            {
                strcpy(object.id, WIZARD_ID);
            }
        }
    }
}

const char *prop_fact(const char *id)
{
    static const char *const FACTS[][2] = {
        {"carrot_bed",
         "A carrot is a root! The plant stores sugar in it during its first "
         "year, and uses it to make flowers in the second one."},
        {"cabbage_bed",
         "A cabbage is a huge bud: leaves wrapped tightly around a short stem. "
         "Broccoli and kale are the same species!"},
        {"tomato_bed",
         "Tomatoes are fruits! A fruit grows from a flower and has the seeds "
         "inside. Cucumbers and peppers are fruits too."},
        {"flower_bed",
         "Flowers attract insects with their colors and smells. The insects "
         "carry pollen from one flower to another, so that seeds can grow."},
        {"sunflowers",
         "Young sunflowers follow the sun from east to west every day. When "
         "they're fully grown, they stop and mostly face east."},
        {"beehive",
         "Bees turn nectar from flowers into honey. In its whole life, a "
         "worker bee makes only about a twelfth of a teaspoon!"},
        {"brno_clock",
         "This clock of black stone is hard to read, even for wizards! Every "
         "day at 11 it drops a glass marble. Come back between 11 and 12 to "
         "catch one."},
        {"parnas_fountain",
         "The Parnas fountain is from the 1690s. The rocks and the statues are "
         "a cave of legends, and fishmongers once kept live carp in its "
         "water."},
        {"market_stall",
         "People have sold vegetables on the Cabbage Market for centuries. "
         "The red cabbages are for the Potion Master: their juice changes "
         "color!"},
        {"tram",
         "Horses pulled the first trams in Brno in 1869. Electric ones came in "
         "1900. This one floats on magnets, or is it a spell? Look under it "
         "at night!"},
        {"brno_dragon",
         "This is the dragon of Brno! Legend says it scared the whole city. "
         "Look closely: it has the scales, the teeth and the tail of a "
         "crocodile."},
        {"brno_wheel",
         "In 1636 a wheelwright bet that he could cut down a tree, make this "
         "wheel and roll it to Brno from Lednice, about 50 km away, in one "
         "day. He won!"},
        {"broomstick",
         "It floats! Gravity pulls it down, so something has to push it up "
         "just as hard. When two forces are balanced, things stay where they "
         "are."},
        {"owl",
         "Owls fly almost without a sound, because soft fringes on their "
         "feathers break up the rushing air. They can turn their heads by 270 "
         "degrees!"},
    };
    for (auto &fact : FACTS)
    {
        if (strcmp(fact[0], id) == 0)
        {
            return fact[1];
        }
    }
    return nullptr;
}

// What the player can do with a prop, or null when that's nothing
static const char *prop_hint(const char *id)
{
    static const char *const HINTS[][2] = {
        {"globe", "Spin the globe"},
        {"blackboard", "Start a math lesson"},
        {"balance", "Solve balance puzzles"},
        {"molecules", "Build molecules"},
        {"pea_plants", "Cross pea plants"},
        {"seed_bed", "Take care of the garden bed"},
        {"carrot_bed", "Look at the carrots"},
        {"cabbage_bed", "Look at the cabbages"},
        {"tomato_bed", "Look at the tomatoes"},
        {"flower_bed", "Look at the flowers"},
        {"sunflowers", "Look at the sunflowers"},
        {"beehive", "Watch the bees"},
        {"brno_clock", "Look at the clock"},
        {"parnas_fountain", "Look at the fountain"},
        {"market_stall", "Look at the cabbages"},
        {"tram", "Look at the tram"},
        {"brno_dragon", "Look at the dragon"},
        {"brno_wheel", "Look at the wheel"},
        {"cauldron", "Mix a potion"},
        {"broomstick", "Fly the broom"},
        {"owl", "Look at the owl"},
    };
    for (auto &hint : HINTS)
    {
        if (strcmp(hint[0], id) == 0)
        {
            return hint[1];
        }
    }
    return nullptr;
}

const char *Playtest::location_name()
{
    if (!world.current || !world.current->interior)
    {
        return "Outdoors";
    }

    static const char *const NAMES[][2] = {
        {"cathedral", "Petrov Cathedral"},
        {"castle_school", "Špilberk School of Magic"},
        {"old_town_hall", "Old Town Hall"},
        {"apothecary", "Apothecary"},
        {"town_hall", "Town Hall"},
        {"workshop", "Workshop"},
        {"library", "Library"},
        {"school", "School"},
        {"church", "Church"},
        {"monastery", "Monastery"},
    };
    for (auto &object : iter(world.first->objects))
    {
        for (auto &name : NAMES)
        {
            if (object.place == world.current && strcmp(object.id, name[0]) == 0)
            {
                return name[1];
            }
        }
    }
    return "Interior";
}

Object *Playtest::find_interactable()
{
    Vector2 pos = rect_center(physics.bodies.get_assert(this->player).area);
    Object *closest = nullptr;
    float min_dist = 5.0f;

    for (auto &obj : iter(world.current->objects))
    {
        if (obj.type == Object::Type::building ||
            obj.type == Object::Type::tree || obj.type == Object::Type::npc ||
            (obj.type == Object::Type::prop && prop_hint(obj.id)))
        {
            float dist = vector2_length({obj.x - pos.x, obj.y - pos.y});
            if (dist < min_dist)
            {
                min_dist = dist;
                closest = &obj;
            }
        }
    }

    return closest;
}

Object *Playtest::closeup_object() const
{
    return closeup.globe         ? closeup.globe
           : board_closeup.board ? board_closeup.board
           : garden_closeup.bed  ? garden_closeup.bed
                                 : puzzle_closeup.object;
}

// Whether a key for walking was just pressed
static bool walks_away(const Input &input)
{
    for (int key : {SAPP_KEYCODE_W, SAPP_KEYCODE_A, SAPP_KEYCODE_S,
                    SAPP_KEYCODE_D, SAPP_KEYCODE_UP, SAPP_KEYCODE_DOWN,
                    SAPP_KEYCODE_LEFT, SAPP_KEYCODE_RIGHT})
    {
        if (input.k[key].pressed)
        {
            return true;
        }
    }
    return false;
}

void Playtest::look_at_board(Object *board)
{
    this->board_closeup = {board, MathLesson::create(std::random_device{}())};
}

bool Playtest::closeup_parts(GeneratedObject &parts) const
{
    if (puzzle_closeup.object)
    {
        parts = puzzle_closeup.at("balance")
                    ? genmesh_generate_balance(puzzle_closeup.balance)
                : puzzle_closeup.at("molecules")
                    ? genmesh_generate_molecules(puzzle_closeup.molecules)
                : puzzle_closeup.at("cauldron")
                    ? genmesh_generate_potion(puzzle_closeup.potion)
                    : genmesh_generate_peas(puzzle_closeup.peas);
        return true;
    }

    if (!board_closeup.board ||
        board_closeup.lesson.stage == MathLesson::Stage::picking)
    {
        return false;
    }
    parts = genmesh_generate_lesson(board_closeup.lesson);
    return true;
}

static void describe_lesson(const MathLesson &lesson, char *text, size_t size)
{
    const Sum &sum = lesson.sum;
    switch (lesson.stage)
    {
    case MathLesson::Stage::picking:
        snprintf(text, size, "What would you like to practice?");
        break;
    case MathLesson::Stage::example:
        switch (sum.kind)
        {
        case SumKind::add:
            snprintf(text, size,
                     "Adding puts groups together. %d dots and %d dots make %d "
                     "dots.",
                     sum.a, sum.b, sum.answer());
            break;
        case SumKind::subtract:
            snprintf(text, size,
                     "Taking away leaves less. Start with %d dots and cross out "
                     "%d. There are %d left.",
                     sum.a, sum.b, sum.answer());
            break;
        case SumKind::multiply:
            snprintf(text, size,
                     "Times means equal groups. %d rows with %d dots each make "
                     "%d dots.",
                     sum.a, sum.b, sum.answer());
            break;
        }
        break;
    case MathLesson::Stage::question:
        if (lesson.solved)
            snprintf(text, size, "Yes, it's %d!", sum.answer());
        else if (lesson.wrong)
            snprintf(text, size, "Not quite. %s",
                     sum.kind == SumKind::subtract
                         ? "Count the dots that aren't crossed out."
                         : "Count all the dots and try again.");
        else
            snprintf(text, size, "What's the answer?");
        break;
    case MathLesson::Stage::finished:
        snprintf(text, size, "%sYou got %d of %d right on the first try.",
                 lesson.first_tries == LESSON_QUESTIONS ? "Perfect! "
                                                        : "Well done! ",
                 lesson.first_tries, LESSON_QUESTIONS);
        break;
    }
}

// Moves the camera to the front of an object that's about as tall as a
// blackboard. It looks below the middle, to leave room for the window.
// `offset` is where the camera is from an object that it sees outdoors.
static void look_at_front(EditorCamera &camera, const Object &object,
                          bool interior, Vector3 offset = {0, 0.67f, -1.5f},
                          float pitch = 0)
{
    float yaw = interior ? 180.0f : 0;
    Vector3 eye = Vector3{object.x, object.z, object.y} +
                  Matrix4::rotate_y(-yaw * MATH_DEG_TO_RAD) * offset;
    camera.focus(eye, yaw, pitch);
}

// A button that's big enough to be easy to hit when it only has a digit
static bool answer_button(UiPass &user, const char *text, bool wrong)
{
    AutoLayoutElement el = {};
    el.padding = {4, 18, 4, 18};
    el.margin = {3, 3, 3, 3};
    el.border = {1, 1, 1, 1};

    begin_button_frame(user, text, el,
                       wrong ? Vector4{1.0, 0.7, 0.7, 1.0}
                             : Vector4{1.0, 1.0, 1.0, 1.0},
                       0.5);
    label(user, text, {2.2, 2.2});
    return end_button_frame(user);
}

void Playtest::show_board(UiPass &user, Input &input, EditorCamera &camera)
{
    static const char *const KIND_NAMES[SUM_KIND_COUNT] = {
        "Adding", "Taking away", "Times tables"};
    MathLesson &lesson = this->board_closeup.lesson;

    look_at_front(camera, *this->board_closeup.board,
                  world.current->interior);

    bool answering = lesson.stage == MathLesson::Stage::example ||
                     lesson.stage == MathLesson::Stage::question;
    // A stray key doesn't end a lesson that's under way.
    bool leave = input.k[SAPP_KEYCODE_ESCAPE].pressed ||
                 (!answering && walks_away(input));
    bool next = input.k[SAPP_KEYCODE_E].pressed ||
                input.k[SAPP_KEYCODE_ENTER].pressed;

    char title[64] = "Math lesson";
    if (lesson.stage == MathLesson::Stage::question)
        snprintf(title, sizeof(title), "%s: question %d of %d",
                 KIND_NAMES[(int)lesson.sum.kind], lesson.question + 1,
                 LESSON_QUESTIONS);
    else if (lesson.stage != MathLesson::Stage::picking)
        snprintf(title, sizeof(title), "%s", KIND_NAMES[(int)lesson.sum.kind]);

    char text[256];
    describe_lesson(lesson, text, sizeof(text));

    const Vector2 size = {560, 150};
    WindowInfo info = {title, bottom_window_rect(user, size), true};
    window(user, info, [&] {
        AutoLayoutElement column = {};
        column.width.type = AutoLayoutDimension::autom;
        column.height.type = AutoLayoutDimension::autom;
        column.layout.type = AutoLayout::column;
        AutoLayoutElement row = column;
        row.layout.type = AutoLayout::row;
        const Vector4 green = {0.8, 1.0, 0.8, 1.0};

        user.begin_generic(column, {}, {});
        label_wrapped(user, text, size.x - 20, {1.5, 1.5});
        user.begin_generic(row, {}, {});
        if (!answering)
        {
            for (int i = 0; i < SUM_KIND_COUNT; i++)
            {
                if (button(user, KIND_NAMES[i]))
                {
                    lesson.start((SumKind)i);
                }
            }
        }
        else if (lesson.solved)
        {
            const char *label =
                lesson.stage == MathLesson::Stage::example ? "Try it" : "Next";
            if (button(user, label, green) || next)
            {
                lesson.next();
            }
        }
        else
        {
            int picked = -1;
            for (int i = 0; i < LESSON_CHOICES; i++)
            {
                char choice[16];
                snprintf(choice, sizeof(choice), "%d", lesson.choices[i]);
                // Wrong ones stay, so the others don't move under the mouse.
                if (answer_button(user, choice, lesson.wrong & (1u << i)))
                {
                    picked = i;
                }
            }
            user.end_generic();
            user.begin_generic(row, {}, {});
            if (!lesson.dots && button(user, "Show dots", green))
            {
                lesson.dots = true;
            }
            if (picked >= 0)
            {
                lesson.pick(picked);
            }
        }
        leave |= button(user, "Step back");
        user.end_generic();
        user.end_generic();
    });

    if (leave)
    {
        this->board_closeup = {};
    }
}

bool PuzzleCloseup::at(const char *id) const
{
    return strcmp(object->id, id) == 0;
}

void Playtest::look_at_puzzle(Object *object)
{
    this->puzzle_closeup = {object,
                            BalancePuzzle::create(std::random_device{}()),
                            MoleculePuzzle::create(),
                            PeaPuzzle::create(std::random_device{}()),
                            PotionPuzzle::create(std::random_device{}())};
}

void Playtest::advance_puzzle(int steps)
{
    for (int i = 0; i < steps; i++)
    {
        this->puzzle_closeup.balance.advance(1.0f / STEPS_PER_SECOND);
        this->puzzle_closeup.molecules.advance(1.0f / STEPS_PER_SECOND);
        this->puzzle_closeup.peas.advance(1.0f / STEPS_PER_SECOND);
        this->puzzle_closeup.potion.advance(1.0f / STEPS_PER_SECOND);
    }
}

// The window of a puzzle, with a text and up to two rows of buttons
template <class First, class Second>
static void puzzle_window(UiPass &user, const char *title, const char *text,
                          First &&first_row, Second &&second_row)
{
    const Vector2 size = {560, 160};
    WindowInfo info = {title, bottom_window_rect(user, size), true};
    window(user, info, [&] {
        AutoLayoutElement column = {};
        column.width.type = AutoLayoutDimension::autom;
        column.height.type = AutoLayoutDimension::autom;
        column.layout.type = AutoLayout::column;
        AutoLayoutElement row = column;
        row.layout.type = AutoLayout::row;

        user.begin_generic(column, {}, {});
        label_wrapped(user, text, size.x - 20, {1.5, 1.5});
        user.begin_generic(row, {}, {});
        first_row();
        user.end_generic();
        user.begin_generic(row, {}, {});
        second_row();
        user.end_generic();
        user.end_generic();
    });
}

static const Vector4 GREEN_BUTTON = {0.8, 1.0, 0.8, 1.0};

static void describe_balance(const BalancePuzzle &puzzle, char *text,
                             size_t size)
{
    if (puzzle.stage == BalancePuzzle::Stage::example)
        snprintf(text, size,
                 "A weight pulls harder the further it hangs from the middle. "
                 "%d kg on hook %d pulls as much as %d kg on hook %d.",
                 puzzle.left[0].mass, puzzle.left[0].distance,
                 puzzle.right.mass, puzzle.right.distance);
    else if (puzzle.stage == BalancePuzzle::Stage::finished)
        snprintf(text, size, "%s You balanced them all, and %d of %d on the first try.",
                 puzzle.first_tries == BALANCE_PUZZLES ? "Perfect!"
                                                       : "Well done!",
                 puzzle.first_tries, BALANCE_PUZZLES);
    else if (puzzle.right.distance == 0)
        snprintf(text, size,
                 "Which hook on the right does your %d kg weight go on?",
                 puzzle.right.mass);
    else if (!puzzle.settled())
        snprintf(text, size, "Let's see...");
    else if (!puzzle.solved())
        snprintf(text, size, "%s",
                 puzzle.difference() > 0
                     ? "Your side pulls too hard. Move the weight closer to the "
                       "middle."
                     : "Your side doesn't pull enough. Move the weight further "
                       "out.");
    else if (puzzle.left_count == 1)
        snprintf(text, size, "Balanced! %d x %d is the same as %d x %d.",
                 puzzle.left[0].mass, puzzle.left[0].distance,
                 puzzle.right.mass, puzzle.right.distance);
    else
        snprintf(text, size,
                 "Balanced! %d x %d and %d x %d together are the same as "
                 "%d x %d.",
                 puzzle.left[0].mass, puzzle.left[0].distance,
                 puzzle.left[1].mass, puzzle.left[1].distance,
                 puzzle.right.mass, puzzle.right.distance);
}

void Playtest::show_balance(UiPass &user, Input &input, EditorCamera &camera)
{
    BalancePuzzle &puzzle = this->puzzle_closeup.balance;
    look_at_front(camera, *this->puzzle_closeup.object,
                  world.current->interior);

    bool finished = puzzle.stage == BalancePuzzle::Stage::finished;
    bool leave = input.k[SAPP_KEYCODE_ESCAPE].pressed ||
                 (finished && walks_away(input));
    bool next = input.k[SAPP_KEYCODE_E].pressed ||
                input.k[SAPP_KEYCODE_ENTER].pressed;

    char title[64] = "Balance";
    if (puzzle.stage == BalancePuzzle::Stage::puzzle)
        snprintf(title, sizeof(title), "Balance: puzzle %d of %d",
                 puzzle.number + 1, BALANCE_PUZZLES);
    char text[256];
    describe_balance(puzzle, text, sizeof(text));

    bool choosing =
        puzzle.stage == BalancePuzzle::Stage::puzzle && !puzzle.solved();
    int picked = 0;
    auto hooks = [&] {
        for (int i = 1; choosing && i <= BALANCE_STEPS; i++)
        {
            char hook[16];
            snprintf(hook, sizeof(hook), "%d", i);
            if (answer_button(user, hook,
                              i == puzzle.right.distance && puzzle.settled()))
            {
                picked = i;
            }
        }
    };
    puzzle_window(user, title, text, hooks, [&] {
        if (finished)
        {
            if (button(user, "Play again", GREEN_BUTTON) || next)
            {
                puzzle = BalancePuzzle::create(std::random_device{}());
            }
        }
        else if (!choosing && puzzle.settled() &&
                 (button(user,
                         puzzle.stage == BalancePuzzle::Stage::example
                             ? "Try it"
                             : "Next",
                         GREEN_BUTTON) ||
                  next))
        {
            puzzle.next();
        }
        leave |= button(user, "Step back");
    });
    if (picked)
    {
        puzzle.hang(picked);
    }

    if (leave)
    {
        this->puzzle_closeup = {};
    }
}

static void describe_molecules(const MoleculePuzzle &puzzle, char *text,
                               size_t size)
{
    const int PUZZLES = MOLECULE_COUNT - 1;
    if (puzzle.finished())
    {
        snprintf(text, size, "%s You built them all, and %d of %d on the first try.",
                 puzzle.first_tries == PUZZLES ? "Perfect!" : "Well done!",
                 puzzle.first_tries, PUZZLES);
        return;
    }

    const Molecule &molecule = MOLECULES[puzzle.number];
    char kind[32];
    snprintf(kind, sizeof(kind), "%s", ATOM_NAMES[(int)puzzle.mistaken_kind]);
    kind[0] = (char)tolower(kind[0]);
    if (puzzle.built)
        snprintf(text, size, "%s", molecule.fact);
    else if (puzzle.mistake)
        snprintf(text, size, "%s %s. %s",
                 puzzle.mistake > 0 ? "Not quite, there's too much"
                                    : "Not quite, there isn't enough",
                 kind, molecule.clue);
    else
        snprintf(text, size, "%s", molecule.clue);
}

void Playtest::show_molecules(UiPass &user, Input &input, EditorCamera &camera)
{
    static const Vector4 ATOM_BUTTONS[ATOM_KIND_COUNT] = {
        {1, 1, 1, 1}, {0.75, 0.75, 0.78, 1}, {0.7, 0.8, 1, 1}, {1, 0.7, 0.7, 1}};
    MoleculePuzzle &puzzle = this->puzzle_closeup.molecules;
    look_at_front(camera, *this->puzzle_closeup.object,
                  world.current->interior);

    bool finished = puzzle.finished();
    bool leave = input.k[SAPP_KEYCODE_ESCAPE].pressed ||
                 (finished && walks_away(input));
    bool next = input.k[SAPP_KEYCODE_E].pressed ||
                input.k[SAPP_KEYCODE_ENTER].pressed;

    char title[64] = "Molecules";
    if (!finished && puzzle.number > 0)
        snprintf(title, sizeof(title), "%s: puzzle %d of %d",
                 MOLECULES[puzzle.number].name, puzzle.number,
                 MOLECULE_COUNT - 1);
    char text[256];
    describe_molecules(puzzle, text, sizeof(text));

    bool collecting = !finished && !puzzle.built;
    int picked = -1;
    auto atoms = [&] {
        for (int i = 0; collecting && i < ATOM_KIND_COUNT; i++)
        {
            char name[32];
            snprintf(name, sizeof(name), "+ %s", ATOM_NAMES[i]);
            if (button(user, name, ATOM_BUTTONS[i]))
            {
                picked = i;
            }
        }
    };
    puzzle_window(user, title, text, atoms, [&] {
        if (finished)
        {
            if (button(user, "Play again", GREEN_BUTTON) || next)
            {
                puzzle = MoleculePuzzle::create();
            }
        }
        else if (puzzle.built)
        {
            if (puzzle.assembled >= 1 &&
                (button(user, puzzle.number == 0 ? "Try it" : "Next",
                        GREEN_BUTTON) ||
                 next))
            {
                puzzle.next();
            }
        }
        else
        {
            if (button(user, "Build it", GREEN_BUTTON) || next)
            {
                puzzle.build();
            }
            if (button(user, "Remove last"))
            {
                puzzle.take_back();
            }
        }
        leave |= button(user, "Step back");
    });
    if (picked >= 0)
    {
        puzzle.add((AtomKind)picked);
    }

    if (leave)
    {
        this->puzzle_closeup = {};
    }
}

// By how many of the two genes are purple
static const char *const PEA_GENES[] = {"White + white", "Purple + white",
                                        "Purple + purple"};

static void describe_peas(const PeaPuzzle &puzzle, char *text, size_t size)
{
    int purple = puzzle.purple_children();
    if (puzzle.stage == PeaPuzzle::Stage::example)
        snprintf(text, size,
                 "The dots are genes. A child gets one from each parent, and a "
                 "purple gene hides a white one.");
    else if (puzzle.stage == PeaPuzzle::Stage::finished)
        snprintf(text, size, "%s You solved them all, and %d of %d on the first try.",
                 puzzle.first_tries == PEA_PUZZLES ? "Perfect!" : "Well done!",
                 puzzle.first_tries, PEA_PUZZLES);
    else if (puzzle.about_parent() && puzzle.solved)
        snprintf(text, size,
                 purple == 0   ? "Right! Without any purple genes, all of them "
                                 "are white."
                 : purple == 4 ? "Right! It gives every child a purple gene, so "
                                 "none are white."
                               : "Right! A white child needs a white gene from "
                                 "both of its parents.");
    else if (puzzle.about_parent() && puzzle.wrong)
        snprintf(text, size,
                 "Not that one. Count the white children: each got a white gene "
                 "from both parents.");
    else if (puzzle.about_parent())
        snprintf(text, size,
                 "Now you see the children. Which genes does the parent on the "
                 "left have?");
    else if (puzzle.solved)
        snprintf(text, size,
                 purple == 0   ? "None! White flowers have no purple genes to "
                                 "pass on."
                 : purple == 2 ? "Two! The other two got a white gene from both "
                                 "parents."
                 : purple == 3 ? "Three! Mendel grew many of these: 705 were "
                                 "purple and 224 white, about 3 to 1."
                               : "All four! One parent gives every child a "
                                 "purple gene.");
    else if (puzzle.wrong)
        snprintf(text, size,
                 "Not quite. Look at the genes of each child: one purple gene is "
                 "enough for a purple flower.");
    else
        snprintf(text, size,
                 "How many of the four children will have purple flowers?");
}

void Playtest::show_peas(UiPass &user, Input &input, EditorCamera &camera)
{
    PeaPuzzle &puzzle = this->puzzle_closeup.peas;
    look_at_front(camera, *this->puzzle_closeup.object,
                  world.current->interior);

    bool finished = puzzle.stage == PeaPuzzle::Stage::finished;
    bool leave = input.k[SAPP_KEYCODE_ESCAPE].pressed ||
                 (finished && walks_away(input));
    bool next = input.k[SAPP_KEYCODE_E].pressed ||
                input.k[SAPP_KEYCODE_ENTER].pressed;

    char title[64] = "Pea plants";
    if (puzzle.stage == PeaPuzzle::Stage::puzzle)
        snprintf(title, sizeof(title), "Pea plants: puzzle %d of %d",
                 puzzle.number + 1, PEA_PUZZLES);
    char text[256];
    describe_peas(puzzle, text, sizeof(text));

    int picked = -1;
    auto choices = [&] {
        for (int i = 0; !puzzle.solved && i < puzzle.choice_count(); i++)
        {
            bool wrong = puzzle.wrong & (1u << i);
            char number[16];
            snprintf(number, sizeof(number), "%d", i);
            if (puzzle.about_parent()
                    ? button(user, PEA_GENES[i],
                             wrong ? Vector4{1, 0.7, 0.7, 1}
                                   : Vector4{1, 1, 1, 1})
                    : answer_button(user, number, wrong))
            {
                picked = i;
            }
        }
    };
    puzzle_window(user, title, text, choices, [&] {
        if (finished)
        {
            if (button(user, "Play again", GREEN_BUTTON) || next)
            {
                puzzle = PeaPuzzle::create(std::random_device{}());
            }
        }
        else if (puzzle.solved && puzzle.bloom >= 1 &&
                 (button(user,
                         puzzle.stage == PeaPuzzle::Stage::example ? "Try it"
                                                                   : "Next",
                         GREEN_BUTTON) ||
                  next))
        {
            puzzle.next();
        }
        leave |= button(user, "Step back");
    });
    if (picked >= 0)
    {
        puzzle.pick(picked);
    }

    if (leave)
    {
        this->puzzle_closeup = {};
    }
}

// From the most acid to the most basic
static const char *const POTION_NAMES[POTION_COLORS] = {
    "pink", "magenta", "purple", "blue", "green"};
static const char *const MYSTERY_KINDS[] = {"Acid", "Neutral", "Base"};

static void describe_potion(const PotionPuzzle &puzzle, char *text, size_t size)
{
    const char *target = POTION_NAMES[puzzle.target + POTION_REACH];
    int spare = puzzle.spoons - puzzle.needed;
    if (puzzle.stage == PotionPuzzle::Stage::example)
        snprintf(text, size,
                 "This is red cabbage juice. Acids like lemon turn it pink, and "
                 "bases like baking soda turn it blue and green.");
    else if (puzzle.stage == PotionPuzzle::Stage::finished)
        snprintf(text, size,
                 "%s %d of %d without a mistake. You get a bottle of your "
                 "color-changing potion!",
                 puzzle.perfect == POTION_PUZZLES ? "Perfect!" : "Well done!",
                 puzzle.perfect, POTION_PUZZLES);
    else if (puzzle.about_mystery() && puzzle.solved)
        snprintf(text, size,
                 puzzle.answer() == 0   ? "Right! %s is an acid, so the potion "
                                          "turned pink. Acids often taste sour."
                 : puzzle.answer() == 2 ? "Right! %s is a base. Many things that "
                                          "clean well are bases."
                                        : "Right! %s is neutral. It's neither an "
                                          "acid nor a base, so nothing changed.",
                 puzzle.mystery.name);
    else if (puzzle.about_mystery() && puzzle.wrong)
        snprintf(text, size,
                 "Not quite. It was purple before. Acids move the color to pink, "
                 "and bases to blue and green.");
    else if (puzzle.about_mystery())
        snprintf(text, size,
                 "%s was poured into purple potion. Look at the color now: what "
                 "is it?",
                 puzzle.mystery.name);
    else if (puzzle.solved && spare > 0)
        snprintf(text, size,
                 "It's %s! You used %d spoons, but %d would be enough.", target,
                 puzzle.spoons, puzzle.needed);
    else if (puzzle.solved)
        snprintf(text, size,
                 puzzle.number == 0   ? "It's %s, with as few spoons as possible!"
                 : puzzle.number == 2 ? "It's %s again! The acid and the base "
                                        "canceled out, and the foam was a gas "
                                        "they made: carbon dioxide."
                                      : "It's %s! First you canceled out what was "
                                        "in it, and then you went on to the "
                                        "other side.",
                 target);
    else if (puzzle.spoons > 0 && puzzle.level == puzzle.last_level)
        snprintf(text, size,
                 "It can't change any further that way. Try the other one to make "
                 "it %s.",
                 target);
    else if (puzzle.spoons > 0 && puzzle.fizzes())
        snprintf(text, size,
                 "It fizzes! An acid and a base cancel each other out. Go on until "
                 "it's %s.",
                 target);
    else
        snprintf(text, size,
                 "Make the potion %s, like the glass under the star. Use as few "
                 "spoons as you can.",
                 target);
}

void Playtest::show_potion(UiPass &user, Input &input, EditorCamera &camera)
{
    PotionPuzzle &puzzle = this->puzzle_closeup.potion;
    look_at_front(camera, *this->puzzle_closeup.object,
                  world.current->interior, {0, 1.65f, -1.95f}, -20);

    bool finished = puzzle.stage == PotionPuzzle::Stage::finished;
    bool leave = input.k[SAPP_KEYCODE_ESCAPE].pressed ||
                 (finished && walks_away(input));
    bool next = input.k[SAPP_KEYCODE_E].pressed ||
                input.k[SAPP_KEYCODE_ENTER].pressed;

    char title[64] = "Color-changing potion";
    if (puzzle.stage == PotionPuzzle::Stage::puzzle)
        snprintf(title, sizeof(title), "Color-changing potion: puzzle %d of %d",
                 puzzle.number + 1, POTION_PUZZLES);
    char text[256];
    describe_potion(puzzle, text, sizeof(text));

    int spoon = 0, picked = -1;
    auto choices = [&] {
        if (puzzle.solved)
        {
            return;
        }
        if (!puzzle.about_mystery())
        {
            spoon -= button(user, "Lemon juice", {1, 0.95, 0.6, 1});
            spoon += button(user, "Baking soda", {0.75, 0.9, 1, 1});
            return;
        }
        for (int i = 0; i < 3; i++)
        {
            if (button(user, MYSTERY_KINDS[i],
                       puzzle.wrong & (1u << i) ? Vector4{1, 0.7, 0.7, 1}
                                                : Vector4{1, 1, 1, 1}))
            {
                picked = i;
            }
        }
    };
    puzzle_window(user, title, text, choices, [&] {
        if (finished)
        {
            if (button(user, "Play again", GREEN_BUTTON) || next)
            {
                puzzle = PotionPuzzle::create(std::random_device{}());
            }
        }
        else if (puzzle.solved && puzzle.mixing >= 1 &&
                 (button(user,
                         puzzle.stage == PotionPuzzle::Stage::example
                             ? "Try it"
                             : "Next",
                         GREEN_BUTTON) ||
                  next))
        {
            next_potion();
        }
        leave |= button(user, "Step back");
    });
    if (spoon)
    {
        puzzle.add(spoon);
    }
    if (picked >= 0)
    {
        puzzle.pick(picked);
    }

    if (leave)
    {
        this->puzzle_closeup = {};
    }
}

void Playtest::next_potion()
{
    PotionPuzzle &puzzle = this->puzzle_closeup.potion;
    bool finished = puzzle.stage == PotionPuzzle::Stage::finished;
    puzzle.next();
    if (!finished && puzzle.stage == PotionPuzzle::Stage::finished)
    {
        world.player_inventory.add_item("Color-Changing Potion",
                                        "Mixed from red cabbage juice.", 1);
    }
}

struct CropText
{
    const char *name;
    // What it looks like halfway, and when it can be picked
    const char *halfway, *ripe;
    // What the player gets, and how many
    const char *item, *description;
    int count;
};

static const CropText CROPS[CROP_COUNT] = {
    {},
    {"Carrots",
     "The leaves send sugar down into the root. That's what makes a carrot "
     "thick and sweet.",
     "The carrots are ready! You planted seeds, and sunlight, air and water "
     "did the rest.",
     "Carrot", "Grown in the garden.", 12},
    {"Tomatoes",
     "After the flowers get pollen, each of them can turn into a tomato with "
     "seeds inside.",
     "The tomatoes are red and ready! Each one has seeds for many new plants.",
     "Tomato", "Grown in the garden.", 20},
    {"Sunflowers",
     "The stems grow tall to reach more light, and turn the young flowers to "
     "the sun.",
     "The sunflowers are in bloom! One flower can make more than a thousand "
     "seeds.",
     "Sunflower", "Grown in the garden.", 4},
};

void Playtest::look_at_bed(Object *bed)
{
    this->garden_closeup = {bed, 0};
}

void Playtest::advance_waiting(int steps)
{
    // An hour takes two thirds of a second.
    float hours = std::min(this->garden_closeup.waiting,
                           steps * 1.5f / STEPS_PER_SECOND);
    this->garden_closeup.waiting -= hours;
    advance_time(hours);
}

void Playtest::harvest(Object *bed)
{
    if (bed->growth.ripe())
    {
        const CropText &crop = CROPS[(int)bed->growth.crop];
        world.player_inventory.add_item(crop.item, crop.description, crop.count);
        bed->growth.clear();
    }
}

static const char *describe_growth(const PlantGrowth &growth, float time_of_day)
{
    if (growth.crop == Crop::none)
        return "This bed is empty. What do you want to plant?";
    if (growth.ripe())
        return CROPS[(int)growth.crop].ripe;
    if (growth.water <= 0)
        return growth.sprouted()
                   ? "The soil is dry, so the plants stopped growing. Their "
                     "roots need water to drink."
                   : "The soil is dry. A seed only wakes up when it gets "
                     "water.";
    if (!growth.sprouted())
        return "The seeds are soaking up water. They don't need light yet, "
               "because they have food inside.";
    if (!is_daylight(time_of_day))
        return "It's dark. Leaves need sunlight to make food, so the plants "
               "wait for the morning.";
    if (growth.grown < 0.6f)
        return "They're up! Leaves make food from sunlight, air and water. "
               "That's photosynthesis.";
    return CROPS[(int)growth.crop].halfway;
}

void Playtest::show_bed(UiPass &user, Input &input, EditorCamera &camera)
{
    Object *bed = this->garden_closeup.bed;
    PlantGrowth &growth = bed->growth;
    // From above, to see both the soil and tall sunflowers
    look_at_front(camera, *bed, world.current->interior, {0, 1.2f, -2.4f}, -14);

    bool empty = growth.crop == Crop::none;
    bool ripe = growth.ripe();
    bool waiting = this->garden_closeup.waiting > 0;
    bool thirsty = !empty && !ripe && growth.water < 0.5f;
    bool leave = input.k[SAPP_KEYCODE_ESCAPE].pressed || walks_away(input);
    bool next = input.k[SAPP_KEYCODE_E].pressed ||
                input.k[SAPP_KEYCODE_ENTER].pressed;

    char title[64] = "Garden bed";
    if (!empty)
        snprintf(title, sizeof(title), "%s: %d%% grown",
                 CROPS[(int)growth.crop].name, (int)(growth.grown * 100));

    auto actions = [&] {
        for (int i = 1; empty && i < CROP_COUNT; i++)
        {
            if (button(user, CROPS[i].name, GREEN_BUTTON))
            {
                growth.plant((Crop)i);
            }
        }
        // The buttons stay while the time passes, but only work after that.
        if (ripe && (button(user, "Harvest", GREEN_BUTTON) || next))
        {
            harvest(bed);
        }
        if (thirsty)
        {
            if (button(user, "Water", {0.7, 0.85, 1, 1}) || next)
            {
                growth.pour_water();
                next = false;
            }
        }
        if (!empty && !ripe)
        {
            if ((button(user, "Wait an hour") || (next && !thirsty)) &&
                !waiting)
            {
                this->garden_closeup.waiting = 1;
            }
        }
    };
    puzzle_window(user, title, describe_growth(growth, world.time_of_day),
                  actions, [&] { leave |= button(user, "Step back"); });

    if (leave)
    {
        this->garden_closeup = {};
    }
}

// How high above the horizon to look at the globe from, in degrees. The view of
// a continent is from above or below it, but not so much that the stand or the
// ground gets in the way.
static float closeup_elevation(int continent)
{
    return continent < 0
               ? 15.0f
               : clamp(CONTINENTS[continent].latitude, -27.0f, 35.0f);
}

// The direction from the globe to the camera
static Vector3 closeup_direction(int continent, float yaw)
{
    float elevation = closeup_elevation(continent) * MATH_DEG_TO_RAD;
    return Matrix4::rotate_y(-yaw * MATH_DEG_TO_RAD) *
           Vector3{0, sinf(elevation), -cosf(elevation)};
}

void Playtest::look_at_globe(Object *globe)
{
    this->closeup = {};
    this->closeup.globe = globe;
    this->closeup.continent = -1;
}

void Playtest::spin_globe(int continent)
{
    GlobeCloseup &view = this->closeup;
    if (!view.globe || view.spinning)
    {
        return;
    }

    view.surprise = continent < 0;
    if (view.surprise)
    {
        if (view.visited == (1u << CONTINENT_COUNT) - 1)
        {
            // Seen them all, so start over but don't repeat the last one.
            view.visited = 1u << view.continent;
        }
        do
        {
            continent = rand() % CONTINENT_COUNT;
        } while (view.visited & (1u << continent));
    }

    float yaw = world.current->interior ? 180.0f : 0;
    float landing = globe_spin_facing(CONTINENTS[continent].longitude,
                                      closeup_direction(continent, yaw));
    view.spin = GlobeSpin::create(view.globe->spin, landing);
    view.continent = continent;
    view.spinning = true;
}

void Playtest::advance_globe(int steps)
{
    GlobeCloseup &view = this->closeup;
    if (!view.globe || !view.spinning)
    {
        return;
    }

    view.spin.time += (float)steps / STEPS_PER_SECOND;
    view.globe->spin = view.spin.angle();
    if (view.spin.done())
    {
        view.spinning = false;
        view.visited |= 1u << view.continent;
    }
}

void Playtest::show_globe(UiPass &user, Input &input, EditorCamera &camera)
{
    GlobeCloseup &view = this->closeup;

    // While the globe picks, the camera waits so it doesn't give it away.
    int shown = view.spinning && view.surprise &&
                        view.spin.time < SURPRISE_SECONDS
                    ? -1
                    : view.continent;
    float yaw = world.current->interior ? 180.0f : 0;
    Vector3 center = Vector3{view.globe->x, view.globe->z, view.globe->y} +
                     GLOBE_CENTER;
    // Looks a bit below the globe, to leave room for the window.
    Vector3 eye = center + closeup_direction(shown, yaw) * 1.25f -
                  Vector3{0, 0.1f, 0};
    camera.focus(eye, yaw, -closeup_elevation(shown));

    char text[256];
    if (view.spinning)
    {
        if (view.surprise)
            snprintf(text, sizeof(text), "Where will it land?");
        else
            snprintf(text, sizeof(text), "Off to %s!",
                     CONTINENTS[view.continent].name);
    }
    else
    {
        snprintf(text, sizeof(text), "%s",
                 view.continent < 0
                     ? "Pick a continent, or press E for a surprise."
                     : CONTINENTS[view.continent].fact);
    }

    bool leave = input.k[SAPP_KEYCODE_ESCAPE].pressed || walks_away(input);

    if (input.k[SAPP_KEYCODE_E].pressed || input.k[SAPP_KEYCODE_ENTER].pressed)
    {
        spin_globe();
    }

    const Vector2 size = {560, 150};
    WindowInfo info = {
        view.continent >= 0 && !view.spinning
            ? CONTINENTS[view.continent].name
            : "Globe",
        bottom_window_rect(user, size),
        true};
    window(user, info, [&] {
        AutoLayoutElement column = {};
        column.width.type = AutoLayoutDimension::autom;
        column.height.type = AutoLayoutDimension::autom;
        column.layout.type = AutoLayout::column;
        AutoLayoutElement row = column;
        row.layout.type = AutoLayout::row;

        user.begin_generic(column, {}, {});
        label_wrapped(user, text, size.x - 20, {1.5, 1.5});
        if (!view.spinning)
        {
            int picked = -2;
            user.begin_generic(row, {}, {});
            for (int i = 0; i < CONTINENT_COUNT; i++)
            {
                if (i == 4)
                {
                    user.end_generic();
                    user.begin_generic(row, {}, {});
                }
                if (button(user, CONTINENTS[i].name))
                {
                    picked = i;
                }
            }
            user.end_generic();

            user.begin_generic(row, {}, {});
            if (button(user, "Surprise me", {0.8, 1.0, 0.8, 1.0}))
            {
                picked = -1;
            }
            leave |= button(user, "Step back");
            user.end_generic();

            if (picked >= -1)
            {
                spin_globe(picked);
            }
        }
        user.end_generic();
    });

    if (leave)
    {
        // The globe doesn't keep spinning when nobody is looking.
        if (view.spinning)
        {
            view.globe->spin = fmodf(view.spin.to, 360.0f);
        }
        this->closeup = {};
    }
}

void Playtest::update(UiPass &user, Input &input, EditorCamera &camera,
                      GuiTransition &transition)
{
    int steps = advance_clock(sapp_frame_duration());

    if (this->current || closeup_object())
    {
        // The world waits, but characters come to a stop and face each other.
        for (int i = 0; i < steps; i++)
        {
            animate_characters();
        }
    }

    // HUD overlay (time clock, location, controls, context hint, and inventory)
    {
        AutoLayoutElement hud = {};
        hud.position = AutoLayoutPosition::absolute;
        hud.offset = {16, 16};
        hud.layout.type = AutoLayout::column;
        hud.padding = {8, 12, 8, 12};
        hud.border = {1, 1, 1, 1};
        hud.width.type = AutoLayoutDimension::autom;
        hud.height.type = AutoLayoutDimension::autom;

        UiBrush bg = UiMakeBrush::make_plain_brush()
                         .squircle(0.75f)
                         .with_solid(0x000000AA)
                         .build();
        UiBrush border = UiMakeBrush::make_plain_brush()
                             .squircle(0.75f)
                             .with_solid(0xFFFFFF33)
                             .build();

        user.begin_generic(hud, bg, border);

        char time_str[64];
        int hours = ((int)floorf(this->world.time_of_day) % 24 + 24) % 24;
        int minutes = ((int)floorf((this->world.time_of_day - floorf(this->world.time_of_day)) * 60.0f) % 60 + 60) % 60;
        snprintf(time_str, sizeof(time_str), "Time: %02d:%02d", hours, minutes);
        label(user, time_str, {1.2f, 1.2f}, UiMakeBrush::make_solid(0xFFFFFFFF));

        char loc_str[64];
        snprintf(loc_str, sizeof(loc_str), "Location: %s", location_name());
        label(user, loc_str, {1.0f, 1.0f}, UiMakeBrush::make_solid(0xAADDFFFF));

        label(user,
              this->flying ? "Controls: WASD/Arrows Fly | Space Up | Shift/C Down | E/Enter Land"
                           : "Controls: WASD/Arrows Move | Space Jump | F Dance | E/Enter Interact",
              {0.9f, 0.9f}, UiMakeBrush::make_solid(0xAAAAAAFF));

        if (this->player != NULL_ID && this->world.current && !closeup_object())
        {
            PhysicsBody &pbody = physics.bodies.get_assert(this->player);
            char context_hint[128] = "";
            bool near_door = false;
            for (auto [bid, b] : iter(physics.bodies))
            {
                if (bid != this->player && b.userdata && rect_vs_rect(pbody.area, b.area))
                {
                    near_door = true;
                    break;
                }
            }

            if (this->flying)
            {
                snprintf(context_hint, sizeof(context_hint), "Height: %d m%s",
                         (int)roundf(player_object()->z),
                         this->landing  ? " | Landing..."
                         : can_land() ? " | [E / Enter] Land"
                                      : " | You can't land here");
            }
            else if (near_door)
            {
                snprintf(context_hint, sizeof(context_hint), "[E / Enter] Enter/Exit Door");
            }
            else
            {
                Object *closest_interactable = find_interactable();
                if (closest_interactable)
                {
                    if (closest_interactable->type == Object::Type::npc)
                    {
                        const char *npc_name = closest_interactable->id[0] != '\0'
                                                   ? closest_interactable->id
                                                   : "Villager";
                        snprintf(context_hint, sizeof(context_hint), "[E / Enter] Talk to %s", npc_name);
                    }
                    else if (closest_interactable->type == Object::Type::tree)
                    {
                        snprintf(context_hint, sizeof(context_hint), "[E / Enter] Harvest Wood");
                    }
                    else if (closest_interactable->type == Object::Type::building)
                    {
                        snprintf(context_hint, sizeof(context_hint), "[E / Enter] Deliver Wood (+5 Coins)");
                    }
                    else if (closest_interactable->type == Object::Type::prop)
                    {
                        snprintf(context_hint, sizeof(context_hint), "[E / Enter] %s",
                                 prop_hint(closest_interactable->id));
                    }
                }
            }

            if (context_hint[0] != '\0')
            {
                label(user, context_hint, {1.05f, 1.05f}, UiMakeBrush::make_solid(0x88FF88FF));
            }
        }

        for (const auto &item : this->world.player_inventory.items)
        {
            char item_str[128];
            snprintf(item_str, sizeof(item_str), "%s x%d", item.name.c_str(), item.amount);
            label(user, item_str, {1.0f, 1.0f}, UiMakeBrush::make_solid(0xCCCCCCFF));
        }

        user.end_generic();
    }

    if (this->current)
    {
        this->enter_pending = false;
        this->jump_pending = false;
        this->dance_pending = false;

        ScriptNode *parent = this->current->parent;

        switch (this->current->type)
        {
        case ScriptNode::Type::event:
            this->current = this->current->next;
            break;
        case ScriptNode::Type::say:
            if (show_say(user, this->current->say) == 0)
            {
                this->current = this->current->next;
            }
            break;
        case ScriptNode::Type::yesno:
            switch (show_yesno(user, this->current->yesno.question))
            {
            case 0:
                this->current = this->current->yesno.yes;
                break;
            case 1:
                this->current = this->current->yesno.no;
                break;
            }
            break;
        case ScriptNode::Type::teleport:
            if (this->current->teleport.target)
            {
                switch_target = this->current->teleport.target;
                transition.begin();
                this->pending = this->current->next;
                this->current = nullptr;
            }
            else
            {
                this->current = this->current->next;
            }
            break;
        case ScriptNode::Type::give_item:
            if (this->current->say[0] != '\0')
            {
                this->world.player_inventory.add_item(this->current->say,
                                                      "Quest reward.", 1);
            }
            this->current = this->current->next;
            break;
        case ScriptNode::Type::check_item:
            if (this->current->yesno.question[0] != '\0' &&
                this->world.player_inventory.has_item(
                    this->current->yesno.question, 1))
            {
                this->current = this->current->yesno.yes;
            }
            else
            {
                this->current = this->current->yesno.no;
            }
            break;
        default:
            assert(false);
        }

        while (!this->current && parent && parent->parent &&
               (parent->parent->type == ScriptNode::Type::yesno ||
                parent->parent->type == ScriptNode::Type::check_item))
        {
            this->current = parent->parent->next;
            parent = parent->parent->parent;
        }

        return;
    }

    if (this->player == NULL_ID)
    {
        return;
    }

    if (this->closeup.globe)
    {
        advance_globe(steps);
        show_globe(user, input, camera);
        return;
    }

    if (this->board_closeup.board)
    {
        show_board(user, input, camera);
        return;
    }

    if (this->garden_closeup.bed)
    {
        advance_waiting(steps);
        show_bed(user, input, camera);
        return;
    }

    if (this->puzzle_closeup.object)
    {
        advance_puzzle(steps);
        if (this->puzzle_closeup.at("balance"))
        {
            show_balance(user, input, camera);
        }
        else if (this->puzzle_closeup.at("molecules"))
        {
            show_molecules(user, input, camera);
        }
        else if (this->puzzle_closeup.at("cauldron"))
        {
            show_potion(user, input, camera);
        }
        else
        {
            show_peas(user, input, camera);
        }
        return;
    }

    simulate(input, transition, steps);

    for (auto &obj : iter(world.current->objects))
    {
        if (obj.type == Object::Type::player)
        {
            camera.follow({obj.x, this->flying ? obj.z : 0, obj.y},
                          world.current->interior ? 180.0f : 0);
        }
    }

    if (transition.switching())
    {
        physics.bodies.deinit();
        this->npcs.deinit();
        world.current = switch_target;
        if (this->pending)
        {
            current = this->pending;
            this->pending = nullptr;
        }
        else if (switch_target != world.first)
        {
            current = world.script->acquire_place_event(switch_target);
        }
        this->npcs = {};
        physics = create_bodies(world.first, *world.current, this->player, this->npcs);
        find_blocked_points();

        if (this->player == NULL_ID)
        {
            return;
        }

        PhysicsBody &player = physics.bodies.get_assert(this->player);

        Vector2 pos = rect_center(player.area);
        camera.lockin({pos.x, 0, pos.y},
                      world.current->interior ? 180.0f : 0);
        switch_target = nullptr;
    }
}
