#include "building.hpp"
#include "construct.hpp"
#include <string.h>

#define FLOOR_HEIGHT 2.0f
#define BUILDING_SIZE 8.0f
// The most floors that fit in a generated object with everything else. Taller
// buildings have plain walls above them.
#define MAX_DETAILED_FLOORS 24

const char *const BUILDING_IDS[] = {"school", "library", "town_hall",
                                    "workshop"};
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

GeneratedObject genmesh_generate_building(int floor_count, const char *id,
                                          unsigned seed)
{
    if (floor_count < 1)
    {
        floor_count = 1;
    }

    GeneratedObject object = {};
    BuildingLook look = find_building_look(id, seed, floor_count);
    const float half = BUILDING_SIZE / 2;
    const float top = FLOOR_HEIGHT * floor_count;
    const Vector3 origin = {0, 0, 0};
    const Color stone = Color::hex(0x8F9298FF);
    const Color white = Color::hex(0xFFFFFFFF);
    const Color glass = Color::hex(0x8CCBF0FF);
    const Color lamplight = Color::hex(0xFFD98AFF);
    const Color dark = Color::hex(0x4C5F78FF);

    // Walls, with a stone base and corners
    object.push_colored_box(
        box_at(origin, {BUILDING_SIZE, top, BUILDING_SIZE}), look.wall);
    object.push_colored_box(
        box_at(origin, {BUILDING_SIZE + 0.12f, 0.32f, BUILDING_SIZE + 0.12f}),
        stone);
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
        object.light_last(lit ? lamplight : dark);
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
            stone);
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

    return object;
}
