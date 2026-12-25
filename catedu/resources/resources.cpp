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
    {"sheep_leg", "./assets/models/sheep_leg.gltf"}};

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
