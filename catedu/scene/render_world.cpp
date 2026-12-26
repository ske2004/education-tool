#include "render_world.hpp"
#include <math.h>
#include "catedu/genobj/building.hpp"
#include "catedu/genobj/ground.hpp"
#include "catedu/genobj/player.hpp"
#include "catedu/genobj/render.hpp"
#include "catedu/genobj/road.hpp"
#include "catedu/genobj/npc.hpp"
#include "catedu/genobj/animal.hpp"
#include "catedu/genobj/tree.hpp"
#include "catedu/genobj/wall.hpp"
#include "catedu/genobj/item.hpp"
#include "catedu/genobj/water.hpp"
#include "catedu/genobj/growth.hpp"
#include "catedu/genobj/high_grass.hpp"
#include "catedu/genobj/prop.hpp"
#include "catedu/genobj/bridge.hpp"
#include "catedu/genobj/castle.hpp"

GenResources get_genres(ResourceSpec &resources)
{
    GenResources result = {};
    result.box =
        resources.models.get_assert(resources.find_model_by_name("cube")).model;
    result.box_shaded =
        resources.models.get_assert(resources.find_model_by_name("cube_shaded"))
            .model;
    result.box_window =
        resources.models.get_assert(resources.find_model_by_name("cube_window"))
            .model;
    result.box_invalid =
        resources.models.get_assert(resources.find_model_by_name("invalid"))
            .model;
    result.selector =
        resources.models.get_assert(resources.find_model_by_name("selector"))
            .model;
    result.grass_floor =
        resources.models.get_assert(resources.find_model_by_name("grass_floor"))
            .model;
    result.spec = &resources;
    return result;
}

void show_backdrop(Renderer &renderer, ResourceSpec &resources, float time_of_day)
{
    Params vs_params = {};

    vs_params.model =
        Matrix4::translate(renderer.camera.position) * Matrix4::scale(32);
    vs_params.lightness = 1.0f;
    
    // Calculate sky color
    float t = time_of_day / 24.0f;
    float angle = t * 3.14159265f * 2.0f;
    float day_intensity = sinf(angle - 3.14159265f / 2.0f) * 0.5f + 0.5f;
    
    Vector4 day_sky = {0.5f, 0.7f, 1.0f, 1.0f};
    Vector4 night_sky = {0.02f, 0.05f, 0.1f, 1.0f};
    Vector4 sunset_sky = {0.8f, 0.4f, 0.2f, 1.0f};
    
    Vector4 sky_color;
    if (day_intensity > 0.5f) {
        float f = (day_intensity - 0.5f) * 2.0f;
        sky_color = {
            sunset_sky.x + (day_sky.x - sunset_sky.x) * f,
            sunset_sky.y + (day_sky.y - sunset_sky.y) * f,
            sunset_sky.z + (day_sky.z - sunset_sky.z) * f, 1.0f};
    } else {
        float f = day_intensity * 2.0f;
        sky_color = {
            night_sky.x + (sunset_sky.x - night_sky.x) * f,
            night_sky.y + (sunset_sky.y - night_sky.y) * f,
            night_sky.z + (sunset_sky.z - night_sky.z) * f, 1.0f};
    }
    
    vs_params.color_mul = sky_color;
    // Set dummy lighting to avoid uninitialized memory issues in shader
    vs_params.light_dir = {0, -1, 0};
    vs_params.light_color = {1, 1, 1, 1};
    vs_params.ambient_color = {1, 1, 1, 1};
    
    renderer.render_model(
        resources.models.get_assert(resources.find_model_by_name("skybox"))
            .model,
        vs_params);
}

Matrix4 place_object_matrix(const Object &object)
{
    return Matrix4::translate({object.x, object.z, object.y});
}

void emit_place_object(GenSink sink, const GenResources &resources,
                       const Object &object, Matrix4 matrix,
                       const Room &room)
{
    if (object.type == Object::Type::prop)
    {
        genobj_emit_prop(sink, resources, object.id, matrix, object.spin);
        if (object.growth.crop != Crop::none || object.growth.water > 0)
        {
            genobj_emit_object(sink, resources,
                               genmesh_generate_growth(object.growth), matrix);
        }
        return;
    }

    GeneratedObject mesh = {};
    CharacterPose pose = CharacterPose::create(object.motion, object.z);

    switch (object.type)
    {
    case Object::Type::road:
        mesh = genmesh_generate_road();
        break;
    case Object::Type::building:
        mesh = genmesh_generate_building(object.floors, object.id,
                                         object.look);
        break;
    case Object::Type::player:
        mesh = genmesh_generate_player(pose, object.id);
        matrix *= character_matrix(object.motion);
        break;
    case Object::Type::wall:
        mesh = genmesh_generate_wall(room.wall_look(object));
        break;
    case Object::Type::tree:
        mesh = genmesh_generate_tree();
        break;
    case Object::Type::npc:
        mesh = genmesh_generate_npc(pose, object.id, object.look);
        matrix *= character_matrix(object.motion);
        break;
    case Object::Type::item:
        mesh = genmesh_generate_item();
        break;
    case Object::Type::animal:
        mesh = genmesh_generate_animal(pose);
        matrix *= character_matrix(object.motion);
        break;
    case Object::Type::water:
        mesh = genmesh_generate_water();
        break;
    case Object::Type::high_grass:
        mesh = genmesh_generate_high_grass();
        break;
    case Object::Type::prop:
        break;
    case Object::Type::castle:
        mesh = genmesh_generate_castle(object.floors);
        break;
    case Object::Type::bridge:
        mesh = genmesh_generate_bridge();
        break;
    }

    genobj_emit_object(sink, resources, mesh, matrix);
}

void emit_place_ground(GenSink sink, const GenResources &resources,
                       const Place &place)
{
    if (place.interior)
    {
        emit_room(sink, resources, place);
    }
    else
    {
        // The floor model's top face sits at y = -0.6.
        sink.draw(sink.user, {&resources.grass_floor, "grass_floor",
                              Matrix4::translate({0, 0.6f, 0}), {1, 1, 1, 1}});
    }
}

// Characters are hidden behind the closeup too, where they'd be distracting.
static bool blocks_closeup(const Object &object, const Object &closeup)
{
    return (object.type == Object::Type::player ||
            object.type == Object::Type::npc ||
            object.type == Object::Type::animal) &&
           vector2_length({object.x - closeup.x, object.y - closeup.y}) < 7.0f;
}

void render_place(Place &place, Renderer &renderer, ResourceSpec &resources,
                  float time_of_day, const Object *closeup,
                  const GeneratedObject *parts)
{
    GenResources gen_resources = get_genres(resources);
    GenRenderSink render = {&renderer, time_of_day};
    // The sun is above, which would leave the front too dark to see well.
    GenRenderSink render_closeup = {&renderer, time_of_day, 0.6f};
    render.indoors = render_closeup.indoors = place.interior;
    Room room = Room::find(place, true);

    for (auto &object : iter(place.objects))
    {
        if (closeup && blocks_closeup(object, *closeup))
        {
            continue;
        }
        if (parts && &object == closeup)
        {
            // They're on the side that the camera is on.
            Matrix4 matrix = place_object_matrix(object);
            genobj_emit_prop(render_closeup.sink(), gen_resources, object.id,
                             matrix, object.spin, true);
            genobj_emit_object(
                render_closeup.sink(), gen_resources, *parts,
                matrix * Matrix4::rotate_y(place.interior ? MATH_PI : 0));
            continue;
        }
        GenRenderSink &sink = &object == closeup ? render_closeup : render;
        emit_place_object(sink.sink(), gen_resources, object,
                          place_object_matrix(object), room);
    }

    if (!place.interior)
    {
        show_backdrop(renderer, resources, time_of_day);
    }
    emit_place_ground(render.sink(), gen_resources, place);
}
