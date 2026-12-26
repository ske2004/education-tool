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

    // Town Hall (east, 5 floors)
    Object *town_hall = outdoor->place_object(
        {Object::Type::building, 5, 14, 0});
    generate_interior(town_hall, disp.world, "town_hall");
    Place *town_hall_interior = town_hall->place;
    // Mayor NPC near center-north of room
    place_with_id(town_hall_interior, Object::Type::npc, 0, -6, "Mayor");
    // A desk for visitors on one side, and a place to wait on the other
    furnish(town_hall_interior,
            {{"rug", 0, -8},       {"lantern", -2, -10}, {"lantern", 2, -10},
             {"bookshelf", -5, ROOM_WALL_SIDE}, {"bookshelf", 5, ROOM_WALL_SIDE},
             {"plant", -5, -9},    {"plant", 7, -10},    {"counter", 5, -7},
             {"counter", 6, -7},   {"counter", 4, -7},   {"chair", 5, -8},
             {"sofa", -4, -6},     {"rug", -4, -5},      {"bench", -4, -2},
             {"bench", -2, -2},    {"bench", 2, -2},     {"bench", 4, -2},
             {"plant", -5, 1},     {"plant", 7, 1}});

    // Warehouse / Engineering Workshop (west, 3 floors)
    Object *warehouse = outdoor->place_object(
        {Object::Type::building, 3, -14, 0});
    generate_interior(warehouse, disp.world, "workshop");
    Place *warehouse_interior = warehouse->place;
    furnish(warehouse_interior,
            {{"workbench", -3, -10}, {"workbench", 3, -10}, {"lantern", 5, -10},
             {"crate", 5, -6},       {"crate", 5, -5},      {"crate", 5, -3},
             {"barrel", -3, -3},     {"barrel", -2, -2},    {"table", 2, -4},
             {"chair", 2, -5},       {"trash_can", 5, -8}});

    // House / Astronomy Library (north, 2 floors)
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

    // School (next to the library, 3 floors)
    Object *school = outdoor->place_object(
        {Object::Type::building, 3, 10, 18});
    generate_interior(school, disp.world, "school");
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
    place_with_id(school_interior, Object::Type::npc, 1, -9, "Teacher");

    // Church (next to the library) and monastery (next to the school)
    Place *church_interior = nullptr, *monastery_interior = nullptr;
    struct
    {
        const char *id;
        float x;
        Place **interior;
    } religious[] = {{"church", -10, &church_interior},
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

    // === Trees and Grass ===
    outdoor->place_object({Object::Type::tree, 0, 6, 10});
    outdoor->place_object({Object::Type::tree, 0, -6, 10});
    outdoor->place_object({Object::Type::tree, 0, 10, 6});
    outdoor->place_object({Object::Type::tree, 0, -10, 6});
    outdoor->place_object({Object::Type::tree, 0, 10, -6});
    outdoor->place_object({Object::Type::tree, 0, -10, -6});
    outdoor->place_object({Object::Type::tree, 0, 6, -10});
    outdoor->place_object({Object::Type::tree, 0, -6, -10});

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
    // A river crossing the southern road
    for (int x = -14; x <= 14; x += 2)
    {
        if (x != 0 && x != -2 && x != 2)
        { // Bridge gap over the road
            outdoor->place_object({Object::Type::water, 0, (float)x, -16});
        }
    }
    // Bridge (road)
    outdoor->place_object({Object::Type::road, 0, 0, -16});

    // === Animals ===
    outdoor->place_object({Object::Type::animal, 0, 9, 9});
    outdoor->place_object({Object::Type::animal, 0, -9, 9});
    outdoor->place_object({Object::Type::animal, 0, -11, 11});

    // === NPCs ===
    place_with_id(outdoor, Object::Type::npc, 4, 4, "Engineer");
    place_with_id(outdoor, Object::Type::npc, -4, 4, "Botanist");
    place_with_id(outdoor, Object::Type::npc, 4, -4, "Librarian");

    // === Educational Quest Items ===
    place_with_id(outdoor, Object::Type::item, 9, 8, "Solar Lens");
    place_with_id(outdoor, Object::Type::item, -8, -8, "Ancient Gear");

    // === Outdoor Plaza & Street Props ===
    place_with_id(outdoor, Object::Type::prop, 3, -3, "fountain");
    place_with_id(outdoor, Object::Type::prop, -3, -3, "bench");
    place_with_id(outdoor, Object::Type::prop, 3, 3, "bench");
    place_with_id(outdoor, Object::Type::prop, -3, 3, "lantern");
    place_with_id(outdoor, Object::Type::prop, 9, -3, "flower_pot");
    place_with_id(outdoor, Object::Type::prop, -9, -3, "barrel");
    place_with_id(outdoor, Object::Type::prop, 7, 13, "street_light");
    place_with_id(outdoor, Object::Type::prop, 12, 13, "street_light");

    // === Player ===
    outdoor->place_object({Object::Type::player, 0, 0, -10});

    // === Scripts ===
    Script *script = disp.world.script;

    // Start event: welcome message introducing Greenville's renewable energy quest
    ScriptNode *start_event = script->create_start_event();
    ScriptNode *welcome = script->append_node(ScriptNode::Type::say, start_event);
    strcpy(welcome->say,
        "Welcome to Greenville! Our town runs on renewable solar energy, focusing sunlight with a Piezo-Quartz Crystal. Visit the Mayor in Town Hall to learn more!");
    script->root = start_event;

    // Town Hall enter event: civic & solar concentrator lesson
    ScriptNode *th_event = script->create_place_event(town_hall_interior);
    ScriptNode *th_say = script->append_node(ScriptNode::Type::say, th_event);
    strcpy(th_say->say,
        "Mayor: Our Piezo-Quartz Crystal is in the west Workshop! Solar concentrators focus sunlight to generate clean electricity. Please retrieve the crystal for our grid!");

    // Warehouse enter event: yesno with gear & piezoelectric mechanics
    ScriptNode *wh_event = script->create_place_event(warehouse_interior);
    ScriptNode *wh_yesno = script->append_node(ScriptNode::Type::yesno, wh_event);
    strcpy(wh_yesno->yesno.question,
        "You found the Piezo-Quartz Crystal! Its lattice converts mechanical gear torque and focused solar heat into voltage. Return it to the Mayor at Town Hall?");

    // Yes branch: give crystal, teleport to Town Hall, then thank-you message
    ScriptNode *yes_event = script->append_node(ScriptNode::Type::event, wh_yesno);
    yes_event->event = ScriptNode::EventType::yes;
    wh_yesno->yesno.yes = yes_event;

    ScriptNode *give = script->append_node(ScriptNode::Type::give_item, yes_event);
    strcpy(give->say, "Crystal");

    ScriptNode *tp = script->append_node(ScriptNode::Type::teleport, yes_event);
    tp->teleport.target = town_hall_interior;

    ScriptNode *thanks = script->append_node(ScriptNode::Type::say, yes_event);
    strcpy(thanks->say,
        "Mayor: Thank you! With the crystal and compound gears multiplying torque, Greenville's renewable microgrid is back at 100% clean power!");

    // No branch: gear ratio mechanics observation
    ScriptNode *no_event = script->append_node(ScriptNode::Type::event, wh_yesno);
    no_event->event = ScriptNode::EventType::no;
    wh_yesno->yesno.no = no_event;

    ScriptNode *no_say = script->append_node(ScriptNode::Type::say, no_event);
    strcpy(no_say->say,
        "You leave the crystal on the workbench to study how step-up gear ratios trade torque for rotational speed...");

    // House / Library enter event: solar astronomy lesson
    ScriptNode *house_event = script->create_place_event(house_interior);
    ScriptNode *house_say = script->append_node(ScriptNode::Type::say, house_event);
    strcpy(house_say->say,
        "Library Notes: Solar astronomy shows Earth's 23.5-degree axial tilt causes seasons. Tracking the sun's azimuth maximizes solar lens efficiency all year!");

    // School enter event: how to look around the classroom
    ScriptNode *school_event = script->create_place_event(school_interior);
    ScriptNode *school_say = script->append_node(ScriptNode::Type::say, school_event);
    strcpy(school_say->say,
        "Welcome to Greenville School! Spin the globe, solve the puzzles and find the microscope, then talk to the Teacher to learn why Earth has seasons.");

    // Church and monastery enter events: what to look for inside
    ScriptNode *church_event = script->create_place_event(church_interior);
    ScriptNode *church_say = script->append_node(ScriptNode::Type::say, church_event);
    strcpy(church_say->say,
        "The colors in stained glass come from metals: cobalt makes it blue, and tiny bits of gold make it red. Talk to the Priest about the bells!");

    ScriptNode *monastery_event = script->create_place_event(monastery_interior);
    ScriptNode *monastery_say = script->append_node(ScriptNode::Type::say, monastery_event);
    strcpy(monastery_say->say,
        "Before the printing press, monks copied books by hand, and a big one could take a year or more. Talk to the Abbot, try the peas, then see the garden!");

    disp.dirty = true;
    return disp;
}
