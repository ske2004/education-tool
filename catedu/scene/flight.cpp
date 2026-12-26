#include "flight.hpp"
#include "catedu/genobj/building.hpp"
#include "catedu/genobj/prop.hpp"
#include <math.h>
#include <string.h>

// Half as wide as the person on the broom
#define RIDER_REACH 0.45f

static float prop_height(const char *id)
{
    static const struct
    {
        const char *id;
        float height;
    } TALL[] = {{"brno_clock", 4.05f},     {"parnas_fountain", 3},
                {"tram", 3.15f},           {"market_stall", 2.25f},
                {"garden_arch", 2.4f},     {"scarecrow", 2.3f},
                {"floating_candles", 2.85f}, {"tree", 3.7f}};
    for (auto &prop : TALL)
    {
        if (strcmp(prop.id, id) == 0)
        {
            return prop.height;
        }
    }
    return 2;
}

float object_height(const Object &object, Vector2 at)
{
    auto inside = [&](float reach) {
        return fabsf(at.x) < reach && fabsf(at.y) < reach;
    };
    switch (object.type)
    {
    case Object::Type::building:
        return building_height(object.floors, object.id, object.look, at);
    case Object::Type::castle:
        return inside(4.3f) ? object.floors * 2 + 3.0f : 0;
    case Object::Type::tree:
        return inside(0.8f) ? 4.0f : 0;
    case Object::Type::wall:
        return at.x > 0 && at.x < 1 && at.y > 0 && at.y < 1 ? 2.0f : 0;
    case Object::Type::prop:
    {
        const PropModel *model = find_prop_model(object.id);
        if (!model || model->footprint.siz.x <= 0)
        {
            return 0;
        }
        Vector2 inner = at - model->footprint.pos;
        return inner.x > 0 && inner.y > 0 && inner.x < model->footprint.siz.x &&
                       inner.y < model->footprint.siz.y
                   ? prop_height(object.id)
                   : 0;
    }
    default:
        return 0;
    }
}

float height_under(Place &place, Vector2 position)
{
    float height = 0;
    for (auto &object : iter(place.objects))
    {
        Vector2 at = position - Vector2{object.x, object.y};
        if (fabsf(at.x) > 6 || fabsf(at.y) > 6)
        {
            continue;
        }
        for (float x : {-RIDER_REACH, 0.0f, RIDER_REACH})
        {
            for (float y : {-RIDER_REACH, 0.0f, RIDER_REACH})
            {
                height = fmaxf(height, object_height(object, at + Vector2{x, y}));
            }
        }
    }
    return height;
}

const char *star_fact(Place &place, const Object &star)
{
    static const char *const FACTS[][2] = {
        {"brno_clock",
         "You caught a star! You stay in the air because the broom pushes you "
         "up as hard as gravity pulls you down. Push harder, and you rise."},
        {"cathedral",
         "You flew between the spires of Petrov! In real life they're 84 "
         "meters tall, so you can see them from all over Brno."},
        {"castle_school",
         "You're over Špilberk! Castles stand on hills because from up high you "
         "see further, so guards could spot an enemy early."},
        {"old_town_hall",
         "You're over the tower of the Old Town Hall! It's cooler up high: for "
         "every 100 meters up, the air gets almost 1 degree colder."},
        {"monastery",
         "You're over the abbey! Gregor Mendel watched the weather here too. In "
         "1870 a tornado hit Brno, and he wrote a report about it."},
    };
    const char *result = "You caught a star! From up here, the town looks like a "
                         "map.";
    float closest = 6;
    for (auto &object : iter(place.objects))
    {
        float distance = vector2_length({object.x - star.x, object.y - star.y});
        for (auto &fact : FACTS)
        {
            if (strcmp(object.id, fact[0]) == 0 && distance < closest)
            {
                closest = distance;
                result = fact[1];
            }
        }
    }
    return result;
}
