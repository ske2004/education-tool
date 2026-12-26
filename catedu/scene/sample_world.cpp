#include "sample_world.hpp"
#include "room.hpp"
#include <cassert>
#include <cstring>

static void generate_interior(Object *object, World &world, const char *id)
{
    strcpy(object->id, id);
    object->place = world.places.alloc();
    *object->place = Place::create();
    object->place->interior = true;
    build_room(object->place, object->floors);

    // Everybody starts in the middle of the room.
    object->place->place_object({Object::Type::player, 0, 0,
                                 (float)room_middle(object->floors)});
}

struct Furniture
{
    const char *id;
    float x, y;
};

static Object *place_with_id(Place *place, Object::Type type, float x, float y,
                             const char *id)
{
    Object obj = {type, 0, x, y};
    if (id)
    {
        strncpy(obj.id, id, sizeof(obj.id) - 1);
        obj.id[sizeof(obj.id) - 1] = '\0';
    }
    Object *placed = place->place_object(obj);
    if (placed && id)
    {
        strncpy(placed->id, id, sizeof(placed->id) - 1);
        placed->id[sizeof(placed->id) - 1] = '\0';
    }
    return placed;
}

template <size_t N>
static void furnish(Place *place, const Furniture (&furniture)[N])
{
    for (const Furniture &item : furniture)
    {
        Object *placed =
            place_with_id(place, Object::Type::prop, item.x, item.y, item.id);
        assert(placed && "Something is in the way");
        (void)placed;
    }
}

static void put_in_town(Place *outdoor, const Furniture &item)
{
    const Furniture items[] = {item};
    furnish(outdoor, items);
}

// Freedom Square with its clock, the Cabbage Market, and a tram line
static void build_squares(Place *outdoor)
{
    // The paving claims a tile, so nothing else can stand in the middle of it.
    for (float x : {-10.0f, -6.0f})
    {
        for (float y : {-10.0f, -6.0f})
        {
            put_in_town(outdoor, {"cobbles", x + 1, y + 1});
            put_in_town(outdoor, {"cobbles", x + 15, y + 1});
        }
    }
    furnish(outdoor,
            {{"brno_clock", -7, -7},    {"bench", -10, -4},
             {"bench", -4, -4},         {"lantern", -3, -3},
             {"lantern", -10, -10},     {"broomstick", -8, -11},
             {"parnas_fountain", 7, -7}, {"market_stall", 4, -11},
             {"market_stall", 7, -11},  {"market_stall", 10, -11},
             {"lantern", 3, -3},        {"bench", 10, -7},
             {"flower_pot", 9, -3}});

    // Stars to catch on the broom, over the clock, between the spires of the
    // cathedral, and over the castle, the town hall and the abbey
    const Vector3 stars[] = {{-7, 5.5f, -7}, {-10, 11, 15}, {-24, 16.5f, 18.5f},
                             {17, 16.7f, -3}, {20, 13.5f, 18}};
    for (Vector3 at : stars)
    {
        Object star = {Object::Type::prop, 0, at.x, at.z, at.y};
        strcpy(star.id, "sky_star");
        outdoor->place_object(star);
    }

    // It stops in front of the apothecary, and goes on past the town hall.
    for (float x = 5; x <= 29; x += 4)
    {
        put_in_town(outdoor, {"tram_rails", x, 7});
    }
    furnish(outdoor, {{"tram", 7, 7}, {"street_light", 3, 8}, {"bench", 5, 9}});
}

// A garden with hedges around it, east of the monastery
static void plant_garden(Place *outdoor)
{
    const int WEST = 26, EAST = 34, SOUTH = 12, NORTH = 24, MIDDLE = 30;
    auto put = [&](const char *id, int x, int y) {
        Furniture item[] = {{id, (float)x, (float)y}};
        furnish(outdoor, item);
    };

    for (int x = WEST; x <= EAST; x++)
    {
        put("hedge", x, NORTH);
        if (x < MIDDLE - 1 || x > MIDDLE + 1)
        {
            put("hedge", x, SOUTH);
        }
    }
    for (int y = SOUTH + 1; y < NORTH; y++)
    {
        put("hedge", WEST, y);
        put("hedge", EAST, y);
    }

    // From the door of the monastery, through the arch, to the scarecrow
    for (int y = SOUTH - 1; y > SOUTH - 3; y--)
    {
        put("garden_path", 20, y);
        put("garden_path", MIDDLE, y);
    }
    for (int x = 21; x < MIDDLE; x++)
    {
        put("garden_path", x, SOUTH - 2);
    }
    put("garden_arch", MIDDLE, SOUTH);
    for (int y = SOUTH + 1; y < NORTH - 1; y++)
    {
        put("garden_path", MIDDLE, y);
    }

    furnish(outdoor,
            {{"carrot_bed", 28, 14},  {"flower_bed", 32, 14},
             {"cabbage_bed", 28, 16}, {"pea_plants", 32, 16},
             {"tomato_bed", 28, 18},  {"sunflowers", 32, 18},
             {"seed_bed", 28, 21},    {"seed_bed", 32, 21},
             {"scarecrow", 30, 23},   {"beehive", 27, 23},
             {"beehive", 28, 23},     {"bench", 32, 23},
             {"barrel", 33, 23}});
    place_with_id(outdoor, Object::Type::npc, 31, 15, "Gardener");
}

Dispatcher generate_sample_world()
{
    Dispatcher disp = Dispatcher::create();
    Place *outdoor = disp.world.first;
    disp.world.current = outdoor;

    // === Roads: vertical arm ===
    outdoor->place_object({Object::Type::road, 0, 0, 0});
    outdoor->place_object({Object::Type::road, 0, 0, 4});
    outdoor->place_object({Object::Type::road, 0, 0, 8});
    outdoor->place_object({Object::Type::road, 0, 0, 12});
    outdoor->place_object({Object::Type::road, 0, 0, -4});
    outdoor->place_object({Object::Type::road, 0, 0, -8});

    // === Roads: horizontal arm ===
    outdoor->place_object({Object::Type::road, 0, 4, 0});
    outdoor->place_object({Object::Type::road, 0, 8, 0});
    outdoor->place_object({Object::Type::road, 0, -4, 0});
    outdoor->place_object({Object::Type::road, 0, -8, 0});

    // === Buildings ===

    // Old Town Hall (east), with the dragon and the wheel on its wall
    Object *town_hall = outdoor->place_object(
        {Object::Type::building, 5, 14, 0});
    generate_interior(town_hall, disp.world, "old_town_hall");
    // Lower than its big hall would make it, next to the tower
    town_hall->floors = 3;
    Place *town_hall_interior = town_hall->place;
    // Mayor NPC near center-north of room
    place_with_id(town_hall_interior, Object::Type::npc, 0, -6, "Mayor");
    // A desk for visitors on one side, and a place to wait on the other
    furnish(town_hall_interior,
            {{"rug", 0, -8},       {"lantern", -2, -10}, {"lantern", 2, -10},
             {"brno_dragon", -4, -10.9f}, {"brno_wheel", 5, -10.9f},
             {"plant", 7, -10},       {"counter", 5, -7},
             {"counter", 6, -7},   {"counter", 4, -7},   {"chair", 5, -8},
             {"sofa", -4, -6},     {"rug", -4, -5},      {"bench", -4, -2},
             {"bench", -2, -2},    {"bench", 2, -2},     {"bench", 4, -2},
             {"plant", -5, 1},     {"plant", 7, 1}});

    // Workshop of the Clockmaker (west, 3 floors)
    Object *warehouse = outdoor->place_object(
        {Object::Type::building, 3, -14, 0});
    generate_interior(warehouse, disp.world, "workshop");
    Place *warehouse_interior = warehouse->place;
    furnish(warehouse_interior,
            {{"workbench", -3, -10}, {"workbench", 3, -10}, {"lantern", 5, -10},
             {"crate", 5, -6},       {"crate", 5, -5},      {"crate", 5, -3},
             {"barrel", -3, -3},     {"barrel", -2, -2},    {"table", 2, -4},
             {"chair", 2, -5},       {"trash_can", 5, -8}});
    place_with_id(warehouse_interior, Object::Type::npc, 0, -8, "Clockmaker");

    // Library (north, 2 floors)
    Object *house = outdoor->place_object(
        {Object::Type::building, 2, 0, 18});
    generate_interior(house, disp.world, "library");
    Place *house_interior = house->place;
    // A row of bookshelves on one side, and a place to read on the other
    furnish(house_interior,
            {{"bookshelf", -2, ROOM_WALL_SIDE}, {"bookshelf", 2, -9}, {"bookshelf", 3, -9},
             {"bookshelf", 4, -9},   {"bookshelf", 2, -7}, {"bookshelf", 3, -7},
             {"bookshelf", 4, -7},   {"sofa", -1, -5},     {"rug", -1, -4},
             {"table", 2, -4},       {"chair", 2, -5},     {"lantern", 0, -5},
             {"plant", 4, -10},      {"plant", 4, -4}});

    // The school of magic in Špilberk castle (west of the cathedral)
    Object *school = outdoor->place_object(
        {Object::Type::building, 3, -24, 18});
    generate_interior(school, disp.world, "castle_school");
    Place *school_interior = school->place;
    // The camera faces the wall with the door, so that's the front of the class
    place_with_id(school_interior, Object::Type::prop, -2, ROOM_WALL_SIDE, "blackboard");
    place_with_id(school_interior, Object::Type::prop, -3, ROOM_WALL_SIDE, "bookshelf");
    place_with_id(school_interior, Object::Type::prop, 3, ROOM_WALL_SIDE, "globe");
    place_with_id(school_interior, Object::Type::prop, 5, -10, "microscope");
    for (int x : {-3, -2, 2, 3})
    {
        place_with_id(school_interior, Object::Type::prop, (float)x, -7,
                      "desk");
    }
    // Far enough from everything else to be the closest thing to use when the
    // player stands in front of them
    place_with_id(school_interior, Object::Type::prop, -3, -4, "molecules");
    place_with_id(school_interior, Object::Type::prop, 3, -4, "balance");
    place_with_id(school_interior, Object::Type::prop, -3, -2, "lantern");
    place_with_id(school_interior, Object::Type::prop, 5, -2, "plant");
    place_with_id(school_interior, Object::Type::prop, 0, -3, "rug");
    place_with_id(school_interior, Object::Type::prop, -3, -9, "plant");
    place_with_id(school_interior, Object::Type::npc, 1, -9, "Headmistress");
    furnish(school_interior, {{"floating_candles", 0, -5},
                              {"floating_candles", -2, -8},
                              {"floating_candles", 3, -9},
                              {"owl", 5, -4}});

    // Apothecary (next to the library, 2 floors)
    Object *apothecary = outdoor->place_object(
        {Object::Type::building, 2, 10, 18});
    generate_interior(apothecary, disp.world, "apothecary");
    Place *apothecary_interior = apothecary->place;
    furnish(apothecary_interior,
            {{"potion_shelf", -2, ROOM_WALL_SIDE}, {"potion_shelf", 2, ROOM_WALL_SIDE},
             {"potion_shelf", 3, ROOM_WALL_SIDE},  {"cauldron", 2, -6},
             {"counter", -2, -7},   {"counter", -2, -6}, {"plant", 4, -10},
             {"barrel", 4, -4},     {"floating_candles", 1, -8}, {"rug", 0, -4}});
    place_with_id(apothecary_interior, Object::Type::npc, -1, -9, "Potion Master");

    // The cathedral (next to the library) and Mendel's abbey (next to the
    // apothecary)
    Place *church_interior = nullptr, *monastery_interior = nullptr;
    struct
    {
        const char *id;
        float x;
        Place **interior;
    } religious[] = {{"cathedral", -10, &church_interior},
                     {"monastery", 20, &monastery_interior}};
    for (auto &item : religious)
    {
        Object *building = place_with_id(outdoor, Object::Type::building,
                                         item.x, 18, item.id);
        building->floors = 3;
        building->place = disp.world.places.alloc();
        *building->place = Place::create();
        building->place->interior = true;
        build_room(building->place, building->floors);
        furnish_room(building->place, building->floors, item.id);
        *item.interior = building->place;
    }
    place_with_id(church_interior, Object::Type::npc, -2, -3, "Priest");
    place_with_id(monastery_interior, Object::Type::npc, 3, -4, "Abbot");

    plant_garden(outdoor);
    build_squares(outdoor);

    // === Trees and Grass ===
    outdoor->place_object({Object::Type::tree, 0, -6, 10});
    outdoor->place_object({Object::Type::tree, 0, -10, 6});
    // The park below the castle
    for (Vector2 tree : {Vector2{-17, 13}, {-17, 20}, {-31, 12}, {-31, 17},
                         {-30, 22}, {-28, 10}, {-20, 8}})
    {
        outdoor->place_object({Object::Type::tree, 0, tree.x, tree.y});
    }

    // High grass patches
    for (int gx = 8; gx <= 12; gx += 2)
    {
        for (int gy = 8; gy <= 12; gy += 2)
        {
            outdoor->place_object(
                {Object::Type::high_grass, 0, (float)gx, (float)gy});
        }
    }
    for (int gx = -12; gx <= -8; gx += 2)
    {
        for (int gy = 8; gy <= 12; gy += 2)
        {
            outdoor->place_object(
                {Object::Type::high_grass, 0, (float)gx, (float)gy});
        }
    }

    // === River ===
    // The Svratka, which crosses the southern road
    // Bridge (road)
    outdoor->place_object({Object::Type::road, 0, 0, -16});
    for (int x = -20; x <= 20; x++)
    {
        for (int y = -17; y <= -15; y++)
        {
            if (x < -2 || x > 1)
            {
                outdoor->place_object(
                    {Object::Type::water, 0, (float)x, (float)y});
            }
        }
    }

    // === Animals ===
    outdoor->place_object({Object::Type::animal, 0, 9, 9});
    outdoor->place_object({Object::Type::animal, 0, -9, 9});
    outdoor->place_object({Object::Type::animal, 0, -11, 11});

    // === NPCs ===
    place_with_id(outdoor, Object::Type::npc, 4, 4, "Engineer");
    place_with_id(outdoor, Object::Type::npc, -4, 4, "Botanist");
    place_with_id(outdoor, Object::Type::npc, 4, -5, "Librarian");
    place_with_id(outdoor, Object::Type::npc, -4, -8, "Eliška");
    place_with_id(outdoor, Object::Type::npc, -22, 11, "Vojta");

    // === Educational Quest Items ===
    place_with_id(outdoor, Object::Type::item, 9, 8, "Solar Lens");
    place_with_id(outdoor, Object::Type::item, -11, -7, "Ancient Gear");

    // === Street Props ===
    place_with_id(outdoor, Object::Type::prop, -3, 3, "lantern");
    place_with_id(outdoor, Object::Type::prop, 3, 3, "bench");
    place_with_id(outdoor, Object::Type::prop, -9, -3, "barrel");
    place_with_id(outdoor, Object::Type::prop, 7, 13, "street_light");
    place_with_id(outdoor, Object::Type::prop, 12, 13, "street_light");
    place_with_id(outdoor, Object::Type::prop, -21, 13, "lantern");
    place_with_id(outdoor, Object::Type::prop, -27, 13, "lantern");

    // === Player ===
    outdoor->place_object({Object::Type::player, 0, 0, -10});

    // === Scripts ===
    Script *script = disp.world.script;

    // Start event: the clock on the square needs a new crystal
    ScriptNode *start_event = script->create_start_event();
    ScriptNode *welcome = script->append_node(ScriptNode::Type::say, start_event);
    strcpy(welcome->say,
        "Welcome to Brno, where science and magic ride the same tram! The black clock on the square is running late, and our spells with it. Find the Mayor in the Old Town Hall, under the dragon!");
    script->root = start_event;

    // Town Hall enter event: what clocks need
    ScriptNode *th_event = script->create_place_event(town_hall_interior);
    ScriptNode *th_say = script->append_node(ScriptNode::Type::say, th_event);
    strcpy(th_say->say,
        "Mayor: Our clock needs a new quartz crystal, or every spell in Brno will come too late! The Clockmaker has one in the workshop, west of the square. Could you bring it to me?");

    // Workshop enter event: how quartz keeps the time
    ScriptNode *wh_event = script->create_place_event(warehouse_interior);
    ScriptNode *wh_yesno = script->append_node(ScriptNode::Type::yesno, wh_event);
    strcpy(wh_yesno->yesno.question,
        "You found the quartz crystal! With electricity it vibrates 32,768 times a second, and a clock counts that to know how late it is. Take it to the Mayor?");

    // Yes branch: give crystal, teleport to Town Hall, then thank-you message
    ScriptNode *yes_event = script->append_node(ScriptNode::Type::event, wh_yesno);
    yes_event->event = ScriptNode::EventType::yes;
    wh_yesno->yesno.yes = yes_event;

    ScriptNode *give = script->append_node(ScriptNode::Type::give_item, yes_event);
    strcpy(give->say, "Quartz Crystal");

    ScriptNode *tp = script->append_node(ScriptNode::Type::teleport, yes_event);
    tp->teleport.target = town_hall_interior;

    ScriptNode *thanks = script->append_node(ScriptNode::Type::say, yes_event);
    strcpy(thanks->say,
        "Mayor: Thank you, now it's on time again! Go to the black clock on the square between 11 and 12. That's when it drops a glass marble, and you can catch it!");

    // No branch: what else quartz does
    ScriptNode *no_event = script->append_node(ScriptNode::Type::event, wh_yesno);
    no_event->event = ScriptNode::EventType::no;
    wh_yesno->yesno.no = no_event;

    ScriptNode *no_say = script->append_node(ScriptNode::Type::say, no_event);
    strcpy(no_say->say,
        "You leave the crystal on the workbench. When you squeeze quartz, it makes a tiny bit of electricity! Scientists call it the piezoelectric effect.");

    // Library enter event: a mathematician from Brno
    ScriptNode *house_event = script->create_place_event(house_interior);
    ScriptNode *house_say = script->append_node(ScriptNode::Type::say, house_event);
    strcpy(house_say->say,
        "Kurt Gödel was born in Brno in 1906. He proved that no list of rules can ever prove everything that's true about numbers. Even magic can't get around that!");

    // Apothecary enter event: a potion that anyone can make
    ScriptNode *potion_event = script->create_place_event(apothecary_interior);
    ScriptNode *potion_say = script->append_node(ScriptNode::Type::say, potion_event);
    strcpy(potion_say->say,
        "It smells of cabbage in here! The cauldron is full of a potion that changes its color. Ask the Potion Master how it works, then mix some yourself!");

    // School enter event: how to look around the classroom
    ScriptNode *school_event = script->create_place_event(school_interior);
    ScriptNode *school_say = script->append_node(ScriptNode::Type::say, school_event);
    strcpy(school_say->say,
        "Welcome to the School of Magic in Špilberk castle! Spin the globe and solve the puzzles, then ask the Headmistress for a hat. Every wizard needs one.");

    // Cathedral and abbey enter events: what they are known for
    ScriptNode *church_event = script->create_place_event(church_interior);
    ScriptNode *church_say = script->append_node(ScriptNode::Type::say, church_event);
    strcpy(church_say->say,
        "Legend says that the Swedes would give up in 1645 if they didn't take Brno by noon. So the cathedral rang its bells an hour early! It still rings noon at 11.");

    ScriptNode *monastery_event = script->create_place_event(monastery_interior);
    ScriptNode *monastery_say = script->append_node(ScriptNode::Type::say, monastery_event);
    strcpy(monastery_say->say,
        "This is the abbey where Gregor Mendel lived. He never cast a spell, but his peas told him how parents pass on traits. Talk to the Abbot, try the peas, then see the garden!");

    disp.dirty = true;
    return disp;
}
