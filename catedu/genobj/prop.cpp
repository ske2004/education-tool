#include "prop.hpp"
#include <string.h>

const PropModel PROP_MODELS[] = {
    {"barrel", 0.5f},  {"car", 0.37f},      {"counter", 0.5f},
    {"crate", 0.5f},   {"tile", 0.7f},      {"pavement", 0.7f},
    {"woodtile", 0.7f}, {"wall", 0.5f},     {"wall_wood", 0.5f},
    {"tree", 0.12f},   {"player", 0.5f},    {"npc", 0.5f},
    {"bench", 0},      {"street_light", 0, "street_light_glow"},
    {"trash_can", 0},  {"flower_pot", 0},   {"fountain", 0},
    {"bookshelf", 0},  {"lantern", 0, "lantern_glow"},
    {"desk", 0},       {"blackboard", 0},   {"microscope", 0},
    {"globe", 0, nullptr, "globe_ball"},
};
const size_t PROP_MODEL_COUNT = sizeof(PROP_MODELS) / sizeof(PROP_MODELS[0]);

const char *const PROP_IDS[] = {
    "bench",   "trash_can", "street_light", "flower_pot", "fountain",
    "bookshelf", "lantern", "desk",         "blackboard", "globe",
    "microscope",
    "barrel",  "car",       "counter",      "crate",      "tile",
    "pavement", "woodtile", "wall",         "wall_wood",  "tree",
    "player",  "npc",
};
const size_t PROP_ID_COUNT = sizeof(PROP_IDS) / sizeof(PROP_IDS[0]);

const PropModel *find_prop_model(const char *id)
{
    for (size_t i = 0; id && i < PROP_MODEL_COUNT; i++)
    {
        if (strcmp(id, PROP_MODELS[i].id) == 0)
        {
            return &PROP_MODELS[i];
        }
    }

    return nullptr;
}

GeneratedObject genmesh_generate_prop()
{
    GeneratedObject obj = {};
    obj.push_colored_box({{-0.4f, 0.0f, -0.4f}, {0.4f, 0.8f, 0.4f}}, Color::hex(0x888888FF));
    return obj;
}
