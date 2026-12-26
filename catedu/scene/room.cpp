#include "room.hpp"
#include "catedu/genobj/construct.hpp"
#include <algorithm>
#include <string.h>

// Everyone leaves a room through the middle of its south wall, no matter how
// big it is.
#define ROOM_SOUTH -12
#define EXIT_DEPTH -11.0f

static RectI room_area(int floors)
{
    int size = std::min(6 + 2 * std::max(floors, 1), 20);
    return {-(size / 2 - 1), ROOM_SOUTH, size, size};
}

int room_middle(int floors)
{
    RectI area = room_area(floors);
    return (area.pos.y * 2 + area.siz.y - 1) / 2;
}

void build_room(Place *place, int floors)
{
    RectI area = room_area(floors);
    int right = area.pos.x + area.siz.x - 1;
    int north = area.pos.y + area.siz.y - 1;
    for (int x = area.pos.x; x <= right; x++)
    {
        place->place_object(
            {Object::Type::wall, 0, (float)x, (float)area.pos.y});
        place->place_object({Object::Type::wall, 0, (float)x, (float)north});
    }
    for (int y = area.pos.y + 1; y < north; y++)
    {
        place->place_object(
            {Object::Type::wall, 0, (float)area.pos.x, (float)y});
        place->place_object({Object::Type::wall, 0, (float)right, (float)y});
    }
}

// Where windows go in the south wall
static const float WINDOWS[] = {-7, -3, 3, 7};

// Whether there's enough wall for a window at `x`
static bool window_fits(RectI area, float x)
{
    return x - 0.9f >= area.pos.x + 1 &&
           x + 0.9f <= area.pos.x + area.siz.x - 1;
}

void furnish_room(Place *place, int floors, const char *id)
{
    RectI area = room_area(floors);
    int left = area.pos.x + 2;
    int right = area.pos.x + area.siz.x - 2;
    int north = area.pos.y + area.siz.y - 2;
    int middle = room_middle(floors);

    auto put = [&](const char *id, int x, float y) {
        Object object = {Object::Type::prop, 0, (float)x, y};
        strcpy(object.id, id);
        place->place_object(object);
    };

    place->place_object({Object::Type::player, 0, 0, (float)middle});

    bool church = strcmp(id, "church") == 0 || strcmp(id, "cathedral") == 0;
    if (church || strcmp(id, "monastery") == 0)
    {
        for (float x : WINDOWS)
        {
            if (window_fits(area, x))
            {
                put("stained_glass", (int)x, ROOM_SOUTH + 1);
            }
        }
    }
    if (church)
    {
        put("altar", 0, north);
        put("rug", 0, north - 1);
        put("lectern", 2, north);
        put("candle_stand", right, north);
        put("candle_stand", left, north);
        // Pews on both sides of the way from the door to the altar
        for (int y = ROOM_SOUTH + 3; y <= north - 2; y += 2)
        {
            for (int x = -6; x <= 8; x += 2)
            {
                if (x != 0 && x >= left && x <= right)
                {
                    put("pew", x, (float)y);
                }
            }
        }
        return;
    }
    if (strcmp(id, "monastery") == 0)
    {
        // A place to copy books by hand, and one to grow peas
        put("lectern", 2, middle);
        if (area.siz.x >= 10)
        {
            put("bookshelf", right, ROOM_WALL_SIDE);
        }
        put("pea_plants", right, north);
        put("pea_plants", right - 1, north);
        put("candle_stand", right, (float)middle - 2);
        put("rug", 1, north - 1);
        if (area.siz.x >= 12)
        {
            put("lectern", 4, middle);
            put("barrel", left, ROOM_SOUTH + 2);
            put("table", left, middle);
            put("chair", left, middle - 1);
            put("pea_plants", left, north);
        }
        return;
    }

    if (strcmp(id, "apothecary") == 0)
    {
        put("cauldron", 2, middle);
        put("potion_shelf", 2, ROOM_WALL_SIDE);
        put("potion_shelf", right - 1, north);
    }
    else
    {
        put("table", 2, middle);
        put("chair", 2, middle - 1);
    }
    if (strcmp(id, "castle_school") == 0)
    {
        put("floating_candles", 0, middle + 1);
        put("owl", right, north);
    }
    if (strcmp(id, "old_town_hall") == 0)
    {
        put("brno_dragon", 0, north);
    }
    put("rug", 2, middle + 1);
    put("plant", right, ROOM_SOUTH + 2);
    put("plant", left, north);
    if (area.siz.x >= 12)
    {
        put("bookshelf", 5, ROOM_WALL_SIDE);
        put("sofa", left + 1, middle);
    }
    if (area.siz.x >= 16)
    {
        put("painting", -5, ROOM_SOUTH + 1);
    }
}

Room Room::find(const Place &place, bool cutaway)
{
    Room room = {};
    room.cutaway = cutaway;
    if (!place.interior)
    {
        return room;
    }

    bool any = false;
    Vector2i low = {}, high = {};
    for (auto &object : iter(const_cast<Place &>(place).objects))
    {
        if (object.type != Object::Type::wall)
        {
            continue;
        }
        Vector2i tile = {(int)ceilf(object.x), (int)ceilf(object.y)};
        low = any ? Vector2i{std::min(low.x, tile.x), std::min(low.y, tile.y)}
                  : tile;
        high = any ? Vector2i{std::max(high.x, tile.x),
                              std::max(high.y, tile.y)}
                   : tile;
        any = true;
    }

    room.area = any ? RectI{low, {high.x - low.x + 1, high.y - low.y + 1}}
                    : RectI{-12, ROOM_SOUTH, 24, 24};
    return room;
}

bool Room::indoors() const
{
    return area.siz.x > 0;
}

WallLook Room::wall_look(const Object &wall) const
{
    if (!indoors())
    {
        return WallLook::outdoor;
    }

    bool near_camera = area.siz.y > 1 &&
                       (int)ceilf(wall.y) == area.pos.y + area.siz.y - 1;
    return cutaway && near_camera ? WallLook::indoor_low : WallLook::indoor;
}

static GeneratedObject generate_floor(RectI area)
{
    static const Color PLANKS[] = {
        Color::hex(0xB98A5EFF), Color::hex(0xC29468FF), Color::hex(0xB08156FF),
        Color::hex(0xBD8E61FF), Color::hex(0xC89B70FF)};
    const float gap = 0.025f;

    GeneratedObject object = {};
    // What's around the room and shows between the planks
    object.push_colored_box({{-100, -1, -100}, {100, -0.03f, 100}},
                            Color::hex(0x2B2A33FF));
    object.push_colored_box(
        {{(float)area.pos.x, -0.03f, (float)area.pos.y},
         {(float)(area.pos.x + area.siz.x), -0.02f,
          (float)(area.pos.y + area.siz.y)}},
        Color::hex(0x7A5638FF));

    int rows = std::min(area.siz.y * 2, 48);
    float depth = (float)area.siz.y / rows;
    float left = (float)area.pos.x, right = left + area.siz.x;
    for (int i = 0; i < rows; i++)
    {
        // Two planks in a row, which don't end next to the ones before them
        float end = lerp(left, right, 0.25f + 0.17f * (i * 2 % 4));
        float z = area.pos.y + i * depth;
        object.push_colored_box({{left, -0.02f, z}, {end - gap, 0, z + depth - gap}},
                                PLANKS[i * 3 % 5]);
        object.push_colored_box({{end, -0.02f, z}, {right, 0, z + depth - gap}},
                                PLANKS[(i * 7 + 2) % 5]);
    }
    return object;
}

void emit_room(GenSink sink, const GenResources &resources, const Place &place)
{
    Room room = Room::find(place);
    genobj_emit_object(sink, resources, generate_floor(room.area));

    // Curtains would stick out of something that stands in the wall.
    auto covered = [&](float x) {
        for (auto &object : iter(const_cast<Place &>(place).objects))
        {
            if (object.type == Object::Type::prop &&
                fabsf(object.x - x) < 1.4f &&
                fabsf(object.y - EXIT_DEPTH) < 0.35f)
            {
                return true;
            }
        }
        return false;
    };

    GeneratedObject parts = {};
    parts.push_model("room_door", {0, 0, EXIT_DEPTH});
    // Windows are left out where there isn't enough wall.
    for (float x : WINDOWS)
    {
        if (room.area.pos.y != ROOM_SOUTH || !window_fits(room.area, x) ||
            covered(x))
        {
            continue;
        }
        Vector3 position = {x, 0, EXIT_DEPTH};
        parts.push_model("room_window", position);
        parts.push_model("room_window_glass", position,
                         Color::hex(0xA9DCF7FF));
        parts.light_last(Color::hex(0x26365CFF));
    }
    genobj_emit_object(sink, resources, parts);
}
