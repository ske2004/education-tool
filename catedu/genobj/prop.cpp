#include "prop.hpp"
#include <string.h>

const PropModel PROP_MODELS[] = {
    {"barrel", 0.5f, nullptr, nullptr, {-0.57f, -0.57f, 1.14f, 1.14f}},
    {"car", 0.37f, nullptr, nullptr, {-1, -1.56f, 2, 3.44f}},
    {"counter", 0.5f, nullptr, nullptr, {-0.5f, -0.5f, 1, 1}},
    {"crate", 0.5f, nullptr, nullptr, {-0.48f, -0.48f, 0.96f, 0.96f}},
    {"tile", 0.7f},
    {"pavement", 0.7f},
    {"woodtile", 0.7f},
    {"wall", 0.5f, nullptr, nullptr, {0.3f, -0.5f, 0.2f, 1}},
    {"wall_wood", 0.5f, nullptr, nullptr, {0.3f, -0.5f, 0.2f, 1}},
    {"tree", 0.12f, nullptr, nullptr, {-0.7f, -0.7f, 1.4f, 1.4f}},
    {"player", 0.5f, nullptr, nullptr, {-0.4f, -0.4f, 0.8f, 0.8f}},
    {"npc", 0.5f, nullptr, nullptr, {-0.4f, -0.4f, 0.8f, 0.8f}},
    {"bench", 0, nullptr, nullptr, {-0.4f, -0.23f, 0.8f, 0.42f}},
    // Only the pole, people can walk under the lamp.
    {"street_light", 0, "street_light_glow", nullptr,
     {-0.11f, -0.11f, 0.22f, 0.22f}},
    {"trash_can", 0, nullptr, nullptr, {-0.2f, -0.2f, 0.4f, 0.4f}},
    {"flower_pot", 0, nullptr, nullptr, {-0.24f, -0.24f, 0.48f, 0.48f}},
    {"fountain", 0, nullptr, nullptr, {-0.8f, -0.8f, 1.6f, 1.6f}},
    {"bookshelf", 0, nullptr, nullptr, {-0.47f, -0.17f, 0.94f, 0.34f}},
    {"lantern", 0, "lantern_glow", nullptr, {-0.13f, -0.13f, 0.26f, 0.26f}},
    {"desk", 0, nullptr, nullptr, {-0.45f, -0.25f, 0.9f, 0.5f}},
    {"blackboard", 0, nullptr, nullptr, {-0.49f, -0.21f, 0.98f, 0.42f},
     "blackboard_drawing"},
    {"microscope", 0, nullptr, nullptr, {-0.35f, -0.23f, 0.7f, 0.46f}},
    {"balance", 0, nullptr, nullptr, {-0.35f, -0.18f, 0.7f, 0.36f},
     "balance_idle"},
    {"molecules", 0, nullptr, nullptr, {-0.49f, -0.21f, 0.98f, 0.42f},
     "molecules_idle"},
    {"rug", 0},
    {"table", 0, nullptr, nullptr, {-0.55f, -0.55f, 1.1f, 1.1f}},
    {"chair", 0, nullptr, nullptr, {-0.23f, -0.22f, 0.46f, 0.44f}},
    {"sofa", 0, nullptr, nullptr, {-0.88f, -0.37f, 1.76f, 0.74f}},
    {"plant", 0, nullptr, nullptr, {-0.24f, -0.24f, 0.48f, 0.48f}},
    {"painting", 0},
    {"workbench", 0, nullptr, nullptr, {-0.8f, -0.3f, 1.6f, 0.6f}},
    {"pew", 0, nullptr, nullptr, {-0.88f, -0.25f, 1.76f, 0.5f}},
    {"altar", 0, "altar_glow", nullptr, {-1, -0.45f, 2, 0.9f}},
    {"candle_stand", 0, "candle_stand_glow", nullptr,
     {-0.2f, -0.2f, 0.4f, 0.4f}},
    {"lectern", 0, nullptr, nullptr, {-0.33f, -0.24f, 0.66f, 0.48f}},
    {"pea_plants", 0, nullptr, nullptr, {-0.46f, -0.21f, 0.92f, 0.42f},
     "pea_plants_idle"},
    {"stained_glass", 0, "stained_glass_glow"},
    {"seed_bed", 0, nullptr, nullptr, {-0.87f, -0.42f, 1.74f, 0.84f}},
    {"carrot_bed", 0, nullptr, nullptr, {-0.87f, -0.42f, 1.74f, 0.84f}},
    {"cabbage_bed", 0, nullptr, nullptr, {-0.87f, -0.42f, 1.74f, 0.84f}},
    {"tomato_bed", 0, nullptr, nullptr, {-0.87f, -0.42f, 1.74f, 0.84f}},
    {"flower_bed", 0, nullptr, nullptr, {-0.87f, -0.42f, 1.74f, 0.84f}},
    {"sunflowers", 0, nullptr, nullptr, {-0.87f, -0.42f, 1.74f, 0.84f}},
    {"hedge", 0, nullptr, nullptr, {-0.5f, -0.5f, 1, 1}},
    // People walk under the arch, between the hedges next to it.
    {"garden_arch", 0},
    {"garden_path", 0},
    {"beehive", 0, nullptr, nullptr, {-0.3f, -0.26f, 0.6f, 0.52f}},
    {"scarecrow", 0, nullptr, nullptr, {-0.2f, -0.15f, 0.4f, 0.3f}},
    {"brno_clock", 0, "brno_clock_glow", nullptr, {-1, -1, 2, 2}},
    {"parnas_fountain", 0, nullptr, nullptr, {-1.8f, -1.8f, 3.6f, 3.6f}},
    {"market_stall", 0, nullptr, nullptr, {-0.9f, -0.45f, 1.8f, 0.9f}},
    {"tram", 0, "tram_glow", nullptr, {-3, -0.75f, 6, 1.5f}},
    {"tram_rails", 0},
    {"cobbles", 0},
    {"brno_dragon", 0, nullptr, nullptr, {-1.3f, 0.05f, 2.6f, 0.6f}},
    {"brno_wheel", 0, nullptr, nullptr, {-0.8f, 0.05f, 1.6f, 0.4f}},
    {"cauldron", 0, "cauldron_glow", nullptr, {-0.45f, -0.45f, 0.9f, 0.9f},
     "cauldron_idle"},
    {"potion_shelf", 0, nullptr, nullptr, {-0.48f, -0.17f, 0.96f, 0.34f}},
    {"floating_candles", 0, "floating_candles_glow"},
    // It lies wherever somebody lands, and nobody should be stuck in it.
    {"broomstick", 0},
    {"sky_star", 0, "sky_star_glow"},
    {"owl", 0, nullptr, nullptr, {-0.22f, -0.22f, 0.44f, 0.44f}},
    {"globe", 0, nullptr, "globe_ball", {-0.27f, -0.27f, 0.54f, 0.54f}},
};
const size_t PROP_MODEL_COUNT = sizeof(PROP_MODELS) / sizeof(PROP_MODELS[0]);

const char *const PROP_IDS[] = {
    "bench",   "trash_can", "street_light", "flower_pot", "fountain",
    "bookshelf", "lantern", "desk",         "blackboard", "globe",
    "microscope", "balance", "molecules",
    "table",   "chair",     "sofa",         "workbench",  "plant",
    "rug",     "painting",  "pew",          "altar",      "candle_stand",
    "lectern", "pea_plants", "stained_glass",
    "seed_bed", "carrot_bed", "cabbage_bed", "tomato_bed", "flower_bed", "sunflowers",
    "hedge",   "garden_arch", "garden_path", "beehive",   "scarecrow",
    "brno_clock", "parnas_fountain", "market_stall", "tram", "tram_rails", "cobbles",
    "brno_dragon", "brno_wheel", "cauldron", "potion_shelf", "floating_candles",
    "broomstick", "sky_star", "owl",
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
