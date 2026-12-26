#include "building.hpp"
#include "construct.hpp"
#include <math.h>
#include <string.h>

#define FLOOR_HEIGHT 2.0f
#define BUILDING_SIZE 8.0f
// The most floors that fit in a generated object with everything else. Taller
// buildings have plain walls above them.
#define MAX_DETAILED_FLOORS 24

const char *const BUILDING_IDS[] = {"school", "library", "town_hall",
                                    "workshop", "church", "monastery",
                                    "cathedral", "castle_school",
                                    "old_town_hall", "apothecary"};
const size_t BUILDING_ID_COUNT =
    sizeof(BUILDING_IDS) / sizeof(BUILDING_IDS[0]);

// In the order of BUILDING_IDS
static const BuildingLook KNOWN_LOOKS[] = {
    {Color::hex(0xD98B6AFF), Color::hex(0xF6EBD6FF), Color::hex(0x5B6B7AFF),
     Color::hex(0x2F5FA8FF), "sign_school", true, false},
    {Color::hex(0xF0DDB4FF), Color::hex(0xFFF9ECFF), Color::hex(0x9C4A34FF),
     Color::hex(0x3B8052FF), "sign_library", true, true},
    {Color::hex(0xE9E2D2FF), Color::hex(0xFFFFFFFF), Color::hex(0x7C8792FF),
     Color::hex(0x34456EFF), "sign_town_hall", false, false},
    {Color::hex(0x8FB0B5FF), Color::hex(0xE6E3DAFF), Color::hex(0x59636BFF),
     Color::hex(0xD9822BFF), "sign_workshop", false, false},
    {Color::hex(0xEDE4D3FF), Color::hex(0xD6CFC2FF), Color::hex(0x56657AFF),
     Color::hex(0x6B3F22FF), nullptr, true, false},
    {Color::hex(0xEFD59CFF), Color::hex(0xFFF9ECFF), Color::hex(0x9C4A34FF),
     Color::hex(0x5A3A26FF), nullptr, true, false},
    {Color::hex(0xCFC6B8FF), Color::hex(0xB9B0A3FF), Color::hex(0x41525EFF),
     Color::hex(0x4A2F1FFF), nullptr, true, false},
    {Color::hex(0xEADFC8FF), Color::hex(0xD6CFC2FF), Color::hex(0x5B4AA8FF),
     Color::hex(0x5A3A26FF), nullptr, false, false},
    {Color::hex(0xF1E3C4FF), Color::hex(0xFFF9ECFF), Color::hex(0xA8482FFF),
     Color::hex(0x3F5E4AFF), nullptr, true, false},
    {Color::hex(0xC9B6DCFF), Color::hex(0xFFF9ECFF), Color::hex(0x5C4A78FF),
     Color::hex(0x3B8052FF), "sign_potion", true, true},
};

static const Color WALLS[] = {
    Color::hex(0xF2D9A0FF), Color::hex(0xE8B4A0FF), Color::hex(0xB9D3C2FF),
    Color::hex(0xB7CCE0FF), Color::hex(0xEDE3D0FF), Color::hex(0xD8C3DCFF)};
static const Color ROOFS[] = {Color::hex(0x9C4A34FF), Color::hex(0x5B6B7AFF),
                              Color::hex(0x7A5A48FF)};
static const Color DOORS[] = {Color::hex(0xA63D40FF), Color::hex(0x2F6F78FF),
                              Color::hex(0x7A4A2CFF), Color::hex(0x3B8052FF)};

BuildingLook find_building_look(const char *id, unsigned seed, int floor_count)
{
    for (size_t i = 0; i < BUILDING_ID_COUNT; i++)
    {
        if (strcmp(BUILDING_IDS[i], id) == 0)
        {
            return KNOWN_LOOKS[i];
        }
    }

    auto pick = [&](size_t count) {
        seed = seed * 1664525u + 1013904223u;
        return (size_t)(seed >> 16) % count;
    };
#define PICK(array) array[pick(sizeof(array) / sizeof(array[0]))]
    BuildingLook look = {};
    look.wall = PICK(WALLS);
    look.roof = PICK(ROOFS);
    look.door = PICK(DOORS);
#undef PICK
    look.trim = Color::hex(0xFFF9ECFF);
    look.gable = floor_count <= 3;
    look.flower_boxes = look.gable && pick(2) == 0;
    return look;
}

static Box3 box_at(Vector3 bottom, Vector3 size)
{
    return box3_translate(construct_box(Baseline::Bottom, size), bottom);
}

static void add_surfaces(GeneratedObject &object, const BuildingLook &look,
                         Surface walls);

static const Color STONE = Color::hex(0x8F9298FF);
static const Color LAMPLIGHT = Color::hex(0xFFD98AFF);

static void add_surfaces(GeneratedObject &object, const BuildingLook &look,
                         Surface walls)
{
    object.cover(look.wall, walls);
    object.cover(look.roof, look.gable || walls == Surface::masonry
                                ? Surface::roof
                                : Surface::asphalt);
    object.cover(look.door, Surface::wood);
    object.cover(STONE, Surface::rock);
    object.cover(Color::hex(0xA9583FFF), Surface::brick);
}

// A nave with a tower in front, which the door is in
static GeneratedObject generate_church(int floor_count,
                                       const BuildingLook &look)
{
    GeneratedObject object = {};
    const Vector3 origin = {0, 0, 0};
    // The windows need the height of two floors.
    const float top = FLOOR_HEIGHT * (floor_count < 2 ? 2 : floor_count);
    // Ends above the ridge of the roof.
    const float tower = top + 3.4f;
    const Vector3 tower_top = {0, tower, -2.7f};

    object.push_colored_box({{-3.7f, 0, -3.6f}, {3.7f, top, 4}}, look.wall);
    object.push_colored_box({{-3.78f, 0, -3.68f}, {3.78f, 0.4f, 4.08f}}, STONE);
    object.push_model("church_gable", {0, top, 0}, look.wall);
    object.push_model("church_roof", {0, top, 0}, look.roof);

    object.push_colored_box({{-1.3f, 0, -4}, {1.3f, tower, -1.4f}}, look.wall);
    object.push_colored_box({{-1.36f, 0, -4.05f}, {1.36f, 0.4f, -1.4f}}, STONE);
    object.push_colored_box(
        {{-1.36f, top - 0.1f, -4.06f}, {1.36f, top + 0.06f, -1.34f}},
        look.trim);
    object.push_model("church_belfry", tower_top);
    object.push_model("church_spire", tower_top + Vector3{0, 1.7f, 0},
                      look.roof);
    object.push_model("church_cross", tower_top + Vector3{0, 5.25f, 0});

    object.push_model("church_windows", origin);
    // Its colors are dim until the light shines through at night.
    object.push_model("church_glass", origin, Color::hex(0xC4C4C4FF));
    object.light_last(Color::hex(0xFFFFFFFF));
    object.push_model("church_door", origin, look.door);
    object.push_model("church_door_frame", origin);
    add_surfaces(object, look, Surface::plaster);
    return object;
}

// A square building with arches around it, and an onion dome on top
static GeneratedObject generate_monastery(int floor_count,
                                          const BuildingLook &look)
{
    GeneratedObject object = {};
    const Vector3 origin = {0, 0, 0};
    const float half = BUILDING_SIZE / 2;
    const float top = FLOOR_HEIGHT * floor_count;

    object.push_colored_box({{-half, 0, -half}, {half, top, half}}, look.wall);
    object.push_colored_box(
        {{-half - 0.06f, 0, -half - 0.06f}, {half + 0.06f, 0.3f, half + 0.06f}},
        STONE);
    object.push_model("monastery_arcade", origin);
    for (int i = 1; i < floor_count && i < MAX_DETAILED_FLOORS; i++)
    {
        float y = FLOOR_HEIGHT * i;
        object.push_colored_box({{-half - 0.1f, y - 0.07f, -half - 0.1f},
                                 {half + 0.1f, y + 0.07f, half + 0.1f}},
                                look.trim);
        object.push_model("monastery_windows", {0, y, 0});
        object.push_model("monastery_glass", {0, y, 0},
                          Color::hex(0x8CCBF0FF));
        object.light_last(LAMPLIGHT);
    }
    object.push_colored_box({{-half - 0.25f, top - 0.16f, -half - 0.25f},
                             {half + 0.25f, top, half + 0.25f}},
                            look.trim);
    object.push_model("monastery_roof", {0, top, 0}, look.roof);
    object.push_model("monastery_turret", {0, top + 2.0f, 0});
    object.push_model("church_cross", {0, top + 5.35f, 0});
    object.push_model("church_door", origin, look.door);
    object.push_model("church_door_frame", origin);
    add_surfaces(object, look, Surface::plaster);
    return object;
}

// The cathedral on Petrov hill: a nave like that of a church, with two slender
// towers in front and the door between them
static GeneratedObject generate_cathedral(int floor_count,
                                          const BuildingLook &look)
{
    GeneratedObject object = {};
    const Vector3 origin = {0, 0, 0};
    const Color dark = Color::hex(0x4A4038FF);
    const float top = FLOOR_HEIGHT * (floor_count < 2 ? 2 : floor_count);
    const float tower = top + 4.6f;

    object.push_colored_box({{-3.7f, 0, -3.6f}, {3.7f, top, 4}}, look.wall);
    object.push_colored_box({{-3.78f, 0, -3.68f}, {3.78f, 0.4f, 4.08f}}, STONE);
    object.push_colored_box({{-1.8f, 0, -4}, {1.8f, top, -3}}, look.wall);
    object.push_colored_box(
        {{-1.8f, top - 0.1f, -4.08f}, {1.8f, top + 0.12f, -3}}, look.trim);
    object.push_model("church_gable", {0, top, 0}, look.wall);
    object.push_model("church_roof", {0, top, 0}, look.roof);
    for (float x : {-2.7f, 2.7f})
    {
        object.push_colored_box({{x - 1, 0, -4}, {x + 1, tower, -2}},
                                look.wall);
        object.push_colored_box({{x - 1.06f, 0, -4.06f}, {x + 1.06f, 0.4f, -2}},
                                STONE);
        for (float y : {top * 0.5f, top, top + 2.1f})
        {
            object.push_colored_box({{x - 1.07f, y - 0.07f, -4.07f},
                                     {x + 1.07f, y + 0.07f, -1.93f}},
                                    look.trim);
        }
    }
    object.push_model("cathedral_belfry", {0, top + 2.35f, 0});
    object.push_model("cathedral_louvers", {0, top + 2.35f, 0}, dark);
    object.light_last(LAMPLIGHT);
    object.push_model("cathedral_spires", {0, tower, 0}, look.roof);

    object.push_model("church_windows", origin);
    object.push_model("church_glass", origin, Color::hex(0xC4C4C4FF));
    object.light_last(Color::hex(0xFFFFFFFF));
    object.push_model("church_door", origin, look.door);
    object.push_model("church_door_frame", origin);
    add_surfaces(object, look, Surface::masonry);
    return object;
}

// Špilberk castle with round towers, where our school of magic is
static GeneratedObject generate_castle_school(int floor_count,
                                              const BuildingLook &look)
{
    GeneratedObject object = {};
    const Vector3 origin = {0, 0, 0};
    const Color glass = Color::hex(0x8CCBF0FF);
    const Color magic_light = Color::hex(0xB9A4FFFF);
    const float top = FLOOR_HEIGHT * floor_count;
    const float towers = top + 1.6f;

    object.push_colored_box({{-3.45f, 0, -3.45f}, {3.45f, top, 3.45f}},
                            look.wall);
    object.push_colored_box({{-3.55f, 0, -3.55f}, {3.55f, 0.35f, 3.55f}},
                            STONE);
    for (int i = 0; i < floor_count && i < MAX_DETAILED_FLOORS; i++)
    {
        object.push_model("castle_towers", {0, FLOOR_HEIGHT * i, 0});
        object.push_model("castle_glass", {0, FLOOR_HEIGHT * i, 0}, glass);
        object.light_last(LAMPLIGHT);
    }
    object.push_colored_box(
        {{-3.6f, top - 0.12f, -3.6f}, {3.6f, top + 0.05f, 3.6f}}, look.trim);
    object.push_model("castle_battlements", {0, top, 0});
    // The towers go on above the walls.
    object.push_model("castle_towers", {0, towers - FLOOR_HEIGHT, 0});
    object.push_model("castle_tower_tops", {0, towers, 0});
    object.push_model("castle_spires", {0, towers, 0}, look.roof);
    object.push_model("castle_spire_stars", {0, towers, 0});
    object.push_model("castle_keep", {0, top, 0});
    object.push_model("castle_keep_roof", {0, top, 0}, look.roof);
    object.push_model("castle_keep_glass", {0, top, 0}, glass);
    object.light_last(magic_light);

    // The gate, with battlements of its own
    object.push_colored_box({{-1.4f, 0, -4}, {1.4f, 3, -3.4f}}, look.trim);
    for (float x : {-1.15f, -0.38f, 0.38f, 1.15f})
    {
        object.push_colored_box({{x - 0.22f, 3, -4}, {x + 0.22f, 3.4f, -3.6f}},
                                look.trim);
    }
    object.push_model("church_door", origin, look.door);
    object.push_model("church_door_frame", origin);
    add_surfaces(object, look, Surface::masonry);
    return object;
}

// Puts the tower and the portal of Brno's Old Town Hall on a building
static void add_old_town_hall(GeneratedObject &object, float top,
                              const BuildingLook &look)
{
    const float x = 2.75f, z = -3, reach = 1.25f;
    const float tower = top + 4.6f;
    object.push_colored_box(
        {{x - reach, 0, z - reach}, {x + reach, tower, z + reach}}, look.wall);
    object.push_colored_box({{x - reach - 0.05f, 0, z - reach - 0.05f},
                             {x + reach + 0.05f, 0.4f, z + reach + 0.05f}},
                            STONE);
    object.push_colored_box({{x - reach - 0.07f, top + 1.7f, z - reach - 0.07f},
                             {x + reach + 0.07f, top + 1.85f, z + reach + 0.07f}},
                            look.trim);
    object.push_model("old_town_clock", {x, tower - 1.35f, z});
    object.push_model("old_town_tower", {x, tower, z});
    object.push_model("old_town_portal", {0, 0, 0});
}

GeneratedObject genmesh_generate_building(int floor_count, const char *id,
                                          unsigned seed)
{
    if (floor_count < 1)
    {
        floor_count = 1;
    }

    BuildingLook look = find_building_look(id, seed, floor_count);
    if (strcmp(id, "church") == 0)
    {
        return generate_church(floor_count, look);
    }
    if (strcmp(id, "monastery") == 0)
    {
        return generate_monastery(floor_count, look);
    }
    if (strcmp(id, "cathedral") == 0)
    {
        return generate_cathedral(floor_count, look);
    }
    if (strcmp(id, "castle_school") == 0)
    {
        return generate_castle_school(floor_count, look);
    }

    GeneratedObject object = {};
    const float half = BUILDING_SIZE / 2;
    const float top = FLOOR_HEIGHT * floor_count;
    const Vector3 origin = {0, 0, 0};
    const Color white = Color::hex(0xFFFFFFFF);
    const Color glass = Color::hex(0x8CCBF0FF);
    const Color dark = Color::hex(0x4C5F78FF);

    const Surface walls =
        strcmp(id, "school") == 0 ? Surface::brick : Surface::plaster;

    // Walls, with a stone base and corners
    object.push_colored_box(
        box_at(origin, {BUILDING_SIZE, top, BUILDING_SIZE}), look.wall);
    object.push_colored_box(
        box_at(origin, {BUILDING_SIZE + 0.12f, 0.32f, BUILDING_SIZE + 0.12f}),
        STONE);
    for (float x : {-1.0f, 1.0f})
    {
        for (float z : {-1.0f, 1.0f})
        {
            object.push_colored_box(
                box_at({x * (half - 0.12f), 0, z * (half - 0.12f)},
                       {0.36f, top, 0.36f}),
                look.trim);
        }
    }

    // Some floors stay dark at night.
    int detailed = floor_count < MAX_DETAILED_FLOORS ? floor_count
                                                     : MAX_DETAILED_FLOORS;
    for (int i = 0; i < detailed; i++)
    {
        Vector3 floor = {0, FLOOR_HEIGHT * i, 0};
        bool lit = i == 0 || (seed / 7 + i * 5) % 3 != 0;
        object.push_model(i == 0 ? "ground_windows" : "floor_windows", floor);
        object.push_model(i == 0 ? "ground_glass" : "floor_glass", floor,
                          glass);
        object.light_last(lit ? LAMPLIGHT : dark);
        if (i > 0)
        {
            object.push_colored_box(
                box_at(floor - Vector3{0, 0.07f, 0},
                       {BUILDING_SIZE + 0.16f, 0.14f, BUILDING_SIZE + 0.16f}),
                look.trim);
        }
    }

    object.push_model("house_door", origin, look.door);
    object.push_model("house_door_frame", origin);
    if (floor_count > 1)
    {
        if (look.flower_boxes)
        {
            object.push_model("flower_boxes", {0, FLOOR_HEIGHT, 0});
        }
        if (look.sign)
        {
            object.push_model(look.sign, {0, FLOOR_HEIGHT + 1.0f, 0});
        }
    }

    Vector3 roof = {0, top, 0};
    if (look.gable)
    {
        object.push_model("roof_gable", roof, look.roof);
        object.push_model("roof_gable_wall", roof, look.wall);
        object.push_model("roof_gable_trim", roof);
        object.push_colored_box(
            box_at(roof + Vector3{2.4f, 0.8f, 1.3f}, {0.8f, 2.0f, 0.7f}),
            Color::hex(0xA9583FFF));
        object.push_colored_box(
            box_at(roof + Vector3{2.4f, 2.8f, 1.3f}, {0.96f, 0.14f, 0.86f}),
            STONE);
        if (strcmp(id, "old_town_hall") == 0)
        {
            add_old_town_hall(object, top, look);
        }
        add_surfaces(object, look, walls);
        return object;
    }

    object.push_colored_box(
        box_at(roof, {BUILDING_SIZE + 0.5f, 0.24f, BUILDING_SIZE + 0.5f}),
        look.trim);
    object.push_colored_box(
        box_at(roof, {BUILDING_SIZE - 0.2f, 0.28f, BUILDING_SIZE - 0.2f}),
        look.roof);
    // A low wall around the edge
    for (float side : {-1.0f, 1.0f})
    {
        object.push_colored_box(box_at(roof + Vector3{0, 0.2f, side * half},
                                       {BUILDING_SIZE + 0.3f, 0.5f, 0.3f}),
                                look.wall);
        object.push_colored_box(
            box_at(roof + Vector3{side * half, 0.2f, 0},
                   {0.3f, 0.5f, BUILDING_SIZE - 0.3f}),
            look.wall);
        object.push_colored_box(box_at(roof + Vector3{0, 0.7f, side * half},
                                       {BUILDING_SIZE + 0.4f, 0.08f, 0.4f}),
                                look.trim);
        object.push_colored_box(
            box_at(roof + Vector3{side * half, 0.7f, 0},
                   {0.4f, 0.08f, BUILDING_SIZE - 0.4f}),
            look.trim);
    }
    object.push_model("roof_machines", roof + Vector3{0, 0.28f, 0});

    if (strcmp(id, "town_hall") == 0)
    {
        object.push_model("pediment", roof + Vector3{0, 0.76f, 0});
        object.push_model("roof_flag", roof + Vector3{0, 0.28f, 0});
        // Pillars between the windows of the upper floors
        for (float x : {-2.0f, 2.0f})
        {
            if (floor_count > 1)
            {
                object.push_colored_box(
                    box_at({x, FLOOR_HEIGHT, -half},
                           {0.42f, top - FLOOR_HEIGHT, 0.36f}),
                    white);
            }
        }
    }

    add_surfaces(object, look, walls);
    return object;
}

float building_height(int floor_count, const char *id, unsigned seed,
                      Vector2 at)
{
    // Roofs stick out over the walls.
    const float x = fabsf(at.x), z = fabsf(at.y);
    if (x > 4.6f || z > 4.7f)
    {
        return 0;
    }

    int floors = floor_count < 1 ? 1 : floor_count;
    const float top = FLOOR_HEIGHT * floors;
    const bool front = at.y < -1.2f;
    if (strcmp(id, "church") == 0)
    {
        float nave = FLOOR_HEIGHT * max(floors, 2);
        return nave + (x < 1.8f && at.y < -0.9f ? 9.8f : 3.5f);
    }
    if (strcmp(id, "cathedral") == 0)
    {
        float nave = FLOOR_HEIGHT * max(floors, 2);
        return nave + (x > 1.5f && front ? 10.2f : 3.5f);
    }
    if (strcmp(id, "monastery") == 0)
    {
        return top + (x < 1.2f && z < 1.2f ? 6.5f : 2.4f);
    }
    if (strcmp(id, "castle_school") == 0)
    {
        bool keep = x < 2.5f && at.y > -1.6f && at.y < 2.8f;
        return top + (keep ? 9.6f : 5);
    }

    BuildingLook look = find_building_look(id, seed, floors);
    if (strcmp(id, "old_town_hall") == 0 && at.x > 1.1f && front)
    {
        return top + 9.9f;
    }
    return top + (look.gable || strcmp(id, "town_hall") == 0 ? 3.5f : 1.5f);
}
