#include "resources.hpp"

struct ModelProto
{
    const char *name;
    const char *path;
    int submodel;
};

const ModelProto model_protos[] = {
    {"invalid", "./assets/models/cube.gltf", 1},
    {"cube", "./assets/models/cube.gltf"},
    {"cube_shaded", "./assets/models/cube_shaded.gltf"},
    {"cube_window", "./assets/models/cube_window.gltf"},
    {"selector", "./assets/models/cube.gltf", 2},
    {"hitbox", "./assets/models/cube.gltf", 3},
    {"barrel", "./assets/models/barrel.gltf"},
    {"car", "./assets/models/car.gltf"},
    {"counter", "./assets/models/counter.gltf"},
    {"tile", "./assets/models/tile.gltf"},
    {"pavement", "./assets/models/tile.gltf", 1},
    {"woodtile", "./assets/models/tile.gltf", 2},
    {"wall", "./assets/models/wall_edge.gltf"},
    {"wall_wood", "./assets/models/wall_edge.gltf", 1},
    {"crate", "./assets/models/crate.gltf"},
    {"skybox", "./assets/models/skybox.gltf"},
    {"grass_floor", "./assets/models/floor.gltf"},
    {"player", "./assets/models/actor.gltf"},
    {"npc", "./assets/models/actor.gltf", 1},
    {"tree", "./assets/models/tree.gltf"},
    {"bench", "./assets/models/bench.gltf"},
    {"street_light", "./assets/models/street_light.gltf"},
    {"trash_can", "./assets/models/trash_can.gltf"},
    {"flower_pot", "./assets/models/flower_pot.gltf"},
    {"fountain", "./assets/models/fountain.gltf"},
    {"bookshelf", "./assets/models/bookshelf.gltf"},
    {"lantern", "./assets/models/lantern.gltf"},
    {"desk", "./assets/models/desk.gltf"},
    {"blackboard", "./assets/models/blackboard.gltf"},
    {"blackboard_drawing", "./assets/models/blackboard_drawing.gltf"},
    {"globe", "./assets/models/globe.gltf"},
    {"globe_ball", "./assets/models/globe_ball.gltf"},
    {"microscope", "./assets/models/microscope.gltf"},
    {"street_light_glow", "./assets/models/street_light_glow.gltf"},
    {"lantern_glow", "./assets/models/lantern_glow.gltf"},
    {"person_head", "./assets/models/person_head.gltf"},
    {"person_face", "./assets/models/person_face.gltf"},
    {"person_torso", "./assets/models/person_torso.gltf"},
    {"person_sleeve", "./assets/models/person_sleeve.gltf"},
    {"person_hand", "./assets/models/person_hand.gltf"},
    {"person_leg", "./assets/models/person_leg.gltf"},
    {"person_shoe", "./assets/models/person_shoe.gltf"},
    {"person_tie", "./assets/models/person_tie.gltf"},
    {"person_apron", "./assets/models/person_apron.gltf"},
    {"person_backpack", "./assets/models/person_backpack.gltf"},
    {"glasses", "./assets/models/glasses.gltf"},
    {"hair_short", "./assets/models/hair_short.gltf"},
    {"hair_long", "./assets/models/hair_long.gltf"},
    {"hair_bun", "./assets/models/hair_bun.gltf"},
    {"hair_curly", "./assets/models/hair_curly.gltf"},
    {"hat_hard", "./assets/models/hat_hard.gltf"},
    {"hat_straw", "./assets/models/hat_straw.gltf"},
    {"hat_top", "./assets/models/hat_top.gltf"},
    {"hat_chef", "./assets/models/hat_chef.gltf"},
    {"sheep_body", "./assets/models/sheep_body.gltf"},
    {"sheep_head", "./assets/models/sheep_head.gltf"},
    {"sheep_leg", "./assets/models/sheep_leg.gltf"},
    {"chalk_0", "./assets/models/chalk_0.gltf"},
    {"chalk_1", "./assets/models/chalk_1.gltf"},
    {"chalk_2", "./assets/models/chalk_2.gltf"},
    {"chalk_3", "./assets/models/chalk_3.gltf"},
    {"chalk_4", "./assets/models/chalk_4.gltf"},
    {"chalk_5", "./assets/models/chalk_5.gltf"},
    {"chalk_6", "./assets/models/chalk_6.gltf"},
    {"chalk_7", "./assets/models/chalk_7.gltf"},
    {"chalk_8", "./assets/models/chalk_8.gltf"},
    {"chalk_9", "./assets/models/chalk_9.gltf"},
    {"chalk_plus", "./assets/models/chalk_plus.gltf"},
    {"chalk_minus", "./assets/models/chalk_minus.gltf"},
    {"chalk_times", "./assets/models/chalk_times.gltf"},
    {"chalk_equals", "./assets/models/chalk_equals.gltf"},
    {"chalk_question", "./assets/models/chalk_question.gltf"},
    {"chalk_dot", "./assets/models/chalk_dot.gltf"},
    {"balance", "./assets/models/balance.gltf"},
    {"balance_idle", "./assets/models/balance_idle.gltf"},
    {"balance_beam", "./assets/models/balance_beam.gltf"},
    {"balance_weight", "./assets/models/balance_weight.gltf"},
    {"molecules", "./assets/models/molecules.gltf"},
    {"molecules_idle", "./assets/models/molecules_idle.gltf"},
    {"atom", "./assets/models/atom.gltf"},
    {"bond", "./assets/models/bond.gltf"},
    {"chalk_h", "./assets/models/chalk_h.gltf"},
    {"chalk_c", "./assets/models/chalk_c.gltf"},
    {"chalk_n", "./assets/models/chalk_n.gltf"},
    {"chalk_o", "./assets/models/chalk_o.gltf"},
    {"floor_windows", "./assets/models/floor_windows.gltf"},
    {"floor_glass", "./assets/models/floor_glass.gltf"},
    {"ground_windows", "./assets/models/ground_windows.gltf"},
    {"ground_glass", "./assets/models/ground_glass.gltf"},
    {"sign_library", "./assets/models/sign_library.gltf"},
    {"sign_workshop", "./assets/models/sign_workshop.gltf"},
    {"sign_school", "./assets/models/sign_school.gltf"},
    {"sign_town_hall", "./assets/models/sign_town_hall.gltf"},
    {"flower_boxes", "./assets/models/flower_boxes.gltf"},
    {"house_door", "./assets/models/house_door.gltf"},
    {"house_door_frame", "./assets/models/house_door_frame.gltf"},
    {"roof_gable", "./assets/models/roof_gable.gltf"},
    {"roof_gable_wall", "./assets/models/roof_gable_wall.gltf"},
    {"roof_gable_trim", "./assets/models/roof_gable_trim.gltf"},
    {"roof_machines", "./assets/models/roof_machines.gltf"},
    {"roof_flag", "./assets/models/roof_flag.gltf"},
    {"pediment", "./assets/models/pediment.gltf"},
    {"room_door", "./assets/models/room_door.gltf"},
    {"room_window", "./assets/models/room_window.gltf"},
    {"room_window_glass", "./assets/models/room_window_glass.gltf"},
    {"church_windows", "./assets/models/church_windows.gltf"},
    {"church_glass", "./assets/models/church_glass.gltf"},
    {"church_door", "./assets/models/church_door.gltf"},
    {"church_door_frame", "./assets/models/church_door_frame.gltf"},
    {"church_roof", "./assets/models/church_roof.gltf"},
    {"church_gable", "./assets/models/church_gable.gltf"},
    {"church_belfry", "./assets/models/church_belfry.gltf"},
    {"church_spire", "./assets/models/church_spire.gltf"},
    {"church_cross", "./assets/models/church_cross.gltf"},
    {"monastery_arcade", "./assets/models/monastery_arcade.gltf"},
    {"monastery_windows", "./assets/models/monastery_windows.gltf"},
    {"monastery_glass", "./assets/models/monastery_glass.gltf"},
    {"monastery_roof", "./assets/models/monastery_roof.gltf"},
    {"monastery_turret", "./assets/models/monastery_turret.gltf"},
    {"pew", "./assets/models/pew.gltf"},
    {"altar", "./assets/models/altar.gltf"},
    {"altar_glow", "./assets/models/altar_glow.gltf"},
    {"candle_stand", "./assets/models/candle_stand.gltf"},
    {"candle_stand_glow", "./assets/models/candle_stand_glow.gltf"},
    {"lectern", "./assets/models/lectern.gltf"},
    {"pea_plants", "./assets/models/pea_plants.gltf"},
    {"pea_plants_idle", "./assets/models/pea_plants_idle.gltf"},
    {"pea_board", "./assets/models/pea_board.gltf"},
    {"pea_board_empty", "./assets/models/pea_board_empty.gltf"},
    {"pea_flower", "./assets/models/pea_flower.gltf"},
    {"pea_flower_leaf", "./assets/models/pea_flower_leaf.gltf"},
    {"stained_glass", "./assets/models/stained_glass.gltf"},
    {"stained_glass_glow", "./assets/models/stained_glass_glow.gltf"},
    {"person_robe", "./assets/models/person_robe.gltf"},
    {"carrot_bed", "./assets/models/carrot_bed.gltf"},
    {"cabbage_bed", "./assets/models/cabbage_bed.gltf"},
    {"tomato_bed", "./assets/models/tomato_bed.gltf"},
    {"flower_bed", "./assets/models/flower_bed.gltf"},
    {"sunflowers", "./assets/models/sunflowers.gltf"},
    {"hedge", "./assets/models/hedge.gltf"},
    {"garden_arch", "./assets/models/garden_arch.gltf"},
    {"garden_path", "./assets/models/garden_path.gltf"},
    {"beehive", "./assets/models/beehive.gltf"},
    {"scarecrow", "./assets/models/scarecrow.gltf"},
    {"seed_bed", "./assets/models/seed_bed.gltf"},
    {"seed_mound", "./assets/models/seed_mound.gltf"},
    {"seedling", "./assets/models/seedling.gltf"},
    {"carrot_plant", "./assets/models/carrot_plant.gltf"},
    {"tomato_plant", "./assets/models/tomato_plant.gltf"},
    {"tomato_flowers", "./assets/models/tomato_flowers.gltf"},
    {"tomato_fruits", "./assets/models/tomato_fruits.gltf"},
    {"sunflower_stem", "./assets/models/sunflower_stem.gltf"},
    {"sunflower_head", "./assets/models/sunflower_head.gltf"},
    {"hat_wizard", "./assets/models/hat_wizard.gltf"},
    {"sign_potion", "./assets/models/sign_potion.gltf"},
    {"cathedral_spires", "./assets/models/cathedral_spires.gltf"},
    {"cathedral_belfry", "./assets/models/cathedral_belfry.gltf"},
    {"cathedral_louvers", "./assets/models/cathedral_louvers.gltf"},
    {"castle_towers", "./assets/models/castle_towers.gltf"},
    {"castle_glass", "./assets/models/castle_glass.gltf"},
    {"castle_battlements", "./assets/models/castle_battlements.gltf"},
    {"castle_tower_tops", "./assets/models/castle_tower_tops.gltf"},
    {"castle_spires", "./assets/models/castle_spires.gltf"},
    {"castle_spire_stars", "./assets/models/castle_spire_stars.gltf"},
    {"castle_keep", "./assets/models/castle_keep.gltf"},
    {"castle_keep_roof", "./assets/models/castle_keep_roof.gltf"},
    {"castle_keep_glass", "./assets/models/castle_keep_glass.gltf"},
    {"old_town_tower", "./assets/models/old_town_tower.gltf"},
    {"old_town_clock", "./assets/models/old_town_clock.gltf"},
    {"old_town_portal", "./assets/models/old_town_portal.gltf"},
    {"brno_clock", "./assets/models/brno_clock.gltf"},
    {"brno_clock_glow", "./assets/models/brno_clock_glow.gltf"},
    {"parnas_fountain", "./assets/models/parnas_fountain.gltf"},
    {"market_stall", "./assets/models/market_stall.gltf"},
    {"tram", "./assets/models/tram.gltf"},
    {"tram_glow", "./assets/models/tram_glow.gltf"},
    {"tram_rails", "./assets/models/tram_rails.gltf"},
    {"cobbles", "./assets/models/cobbles.gltf"},
    {"brno_dragon", "./assets/models/brno_dragon.gltf"},
    {"brno_wheel", "./assets/models/brno_wheel.gltf"},
    {"cauldron", "./assets/models/cauldron.gltf"},
    {"cauldron_glow", "./assets/models/cauldron_glow.gltf"},
    {"cauldron_idle", "./assets/models/cauldron_idle.gltf"},
    {"potion_juice", "./assets/models/potion_juice.gltf"},
    {"potion_glass", "./assets/models/potion_glass.gltf"},
    {"potion_glass_juice", "./assets/models/potion_glass_juice.gltf"},
    {"potion_star", "./assets/models/potion_star.gltf"},
    {"person_broom", "./assets/models/person_broom.gltf"},
    {"flight_shadow", "./assets/models/flight_shadow.gltf"},
    {"linden", "./assets/models/linden.gltf"},
    {"birch", "./assets/models/birch.gltf"},
    {"spruce", "./assets/models/spruce.gltf"},
    {"tall_grass", "./assets/models/tall_grass.gltf"},
    {"sky_star", "./assets/models/sky_star.gltf"},
    {"sky_star_glow", "./assets/models/sky_star_glow.gltf"},
    {"potion_shelf", "./assets/models/potion_shelf.gltf"},
    {"floating_candles", "./assets/models/floating_candles.gltf"},
    {"floating_candles_glow", "./assets/models/floating_candles_glow.gltf"},
    {"broomstick", "./assets/models/broomstick.gltf"},
    {"owl", "./assets/models/owl.gltf"},
    {"rug", "./assets/models/rug.gltf"},
    {"table", "./assets/models/table.gltf"},
    {"chair", "./assets/models/chair.gltf"},
    {"sofa", "./assets/models/sofa.gltf"},
    {"plant", "./assets/models/plant.gltf"},
    {"painting", "./assets/models/painting.gltf"},
    {"workbench", "./assets/models/workbench.gltf"},
};

ResourceSpec load_resource_spec()
{
    ResourceSpec result = {};

    for (auto &proto : model_protos)
    {
        RawModel raw_model;
        bool ok = RawModel::load_gltf(proto.path, raw_model);
        assert(ok && "Failed to load model");
        Model model;
        ok = Model::load_from_raw(raw_model, model, proto.submodel);
        assert(ok && "Failed to create model");
        raw_model.deinit();
        result.models.allocate({proto.name, model, false});
    }

    return result;
}

ResourceSpec load_resource_names()
{
    ResourceSpec result = {};

    for (auto &proto : model_protos)
    {
        result.models.allocate({proto.name, {}, false});
    }

    return result;
}

bool find_model_source(const char *name, const char **path, int *submodel)
{
    for (auto &proto : model_protos)
    {
        if (strcmp(name, proto.name) == 0)
        {
            *path = proto.path;
            *submodel = proto.submodel;
            return true;
        }
    }

    return false;
}
