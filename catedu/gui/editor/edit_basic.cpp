#include "edit_basic.hpp"
#include "catedu/genobj/tree.hpp"
#include "catedu/scene/world.hpp"
#include <catedu/genobj/grid.hpp>
#include <catedu/genobj/player.hpp>
#include <catedu/genobj/road.hpp>
#include <catedu/genobj/wall.hpp>
#include <catedu/genobj/item.hpp>
#include <catedu/genobj/npc.hpp>
#include <catedu/genobj/animal.hpp>

#include "catedu/genobj/prop.hpp"

void EditBasic::update(Dispatcher &disp, Input &input, Camera &camera,
                       Vector2 viewport, Object::Type type)
{
    Ray3 pointer_ray = camera.screen_to_world_ray(
        input.mouse_pos, viewport);

    float t = 0.0f;
    if (!ray3_vs_horizontal_plane(pointer_ray, 0.0f, &t))
    {
        valid = false;
        return;
    }

    Vector3 at = ray3_at(pointer_ray, t);
    cursor = {floorf(at.x), floorf(at.z)};

    if (input.k[INPUT_MB_LEFT].pressed)
    {
        Object obj = {type, 0, cursor.x, cursor.y};
        if (type == Object::Type::prop) {
            strncpy(obj.id, this->prop_id, sizeof(obj.id) - 1);
        }
        disp.place_object(obj);
    }

    valid = disp.world.current->can_place_objtype(type, cursor.x, cursor.y);
}

void EditBasic::render(Renderer &renderer, GenResources &gen_resources,
                       Object::Type type)
{
    Matrix4 at = Matrix4::translate({cursor.x, 0, cursor.y});

    if (valid && type == Object::Type::prop)
    {
        genobj_render_prop(renderer, gen_resources, prop_id, at);
    }
    else if (valid)
    {
        GeneratedObject obj;

        switch (type)
        {
        case Object::Type::player:
            obj = genmesh_generate_player();
            break;
        case Object::Type::tree:
            obj = genmesh_generate_tree(object_look(cursor.x, cursor.y));
            at *= Matrix4::rotate_y(plant_turn(object_look(cursor.x, cursor.y)));
            break;
        case Object::Type::item:
            obj = genmesh_generate_item();
            break;
        case Object::Type::npc:
            obj = genmesh_generate_npc();
            break;
        case Object::Type::animal:
            obj = genmesh_generate_animal();
            break;
        default:
            assert(false);
            break;
        }

        genobj_render_object(renderer, gen_resources, obj, at);
    }
    else
    {
        genobj_render_model(renderer, gen_resources.selector,
                            at * Matrix4::translate({0, 0.5f, 0}));
    }

    GeneratedObject grid = genmesh_generate_grid(16, 16);
    genobj_render_object(renderer, gen_resources, grid,
                         Matrix4::translate({cursor.x, 0, cursor.y}));
}
