#include "edit_select.hpp"
#include "catedu/genobj/bounds.hpp"
#include "catedu/genobj/generator.hpp"
#include "catedu/genobj/render.hpp"
#include "catedu/sys/input.hpp"

// Approximate visual height of each object type, used for picking.
static float object_pick_height(Object &obj)
{
    switch (obj.type)
    {
    case Object::Type::building:
    case Object::Type::castle:
        return 2.0f * (obj.floors < 1 ? 1 : obj.floors) + 2.0f;
    case Object::Type::tree:
        return 4.0f;
    case Object::Type::player:
    case Object::Type::npc:
        return 2.0f;
    case Object::Type::wall:
        return 2.0f;
    case Object::Type::animal:
    case Object::Type::prop:
    case Object::Type::item:
    case Object::Type::high_grass:
        return 1.0f;
    case Object::Type::road:
    case Object::Type::water:
    case Object::Type::bridge:
        return 0.2f;
    }
    return 1.0f;
}

Object *raycast_object(Place &place, Ray3 ray)
{
    Object *best = nullptr;
    float best_t = INFINITY;

    for (auto &obj : iter(place.objects))
    {
        RectI b = place.object_bounds(obj);
        Box3 box = {
            {(float)b.pos.x, 0.0f, (float)b.pos.y},
            {(float)(b.pos.x + b.siz.x), object_pick_height(obj),
             (float)(b.pos.y + b.siz.y)},
        };

        float t = 0.0f;
        if (ray3_vs_box3(ray, box, INFINITY, &t) && t < best_t)
        {
            best_t = t;
            best = &obj;
        }
    }

    return best;
}

Object *EditSelect::selected(Dispatcher &disp)
{
    if (!has_selection || selected_place != disp.world.current)
    {
        return nullptr;
    }

    for (auto &obj : iter(disp.world.current->objects))
    {
        if (obj.type == selected_type && obj.x == selected_x &&
            obj.y == selected_y)
        {
            return &obj;
        }
    }

    // The object was deleted or undone.
    has_selection = false;
    return nullptr;
}

void EditSelect::select(Dispatcher &disp, Object *obj)
{
    has_selection = true;
    selected_place = disp.world.current;
    selected_type = obj->type;
    selected_x = obj->x;
    selected_y = obj->y;
}

void EditSelect::deselect()
{
    has_selection = false;
}

void EditSelect::update(Dispatcher &disp, Input &input, Camera &camera,
                        Vector2 viewport)
{
    Ray3 ray = camera.screen_to_world_ray(input.mouse_pos, viewport);
    Object *hit = raycast_object(*disp.world.current, ray);

    has_hover = hit != nullptr;
    if (hit)
    {
        hover_bounds = disp.world.current->object_bounds(*hit);
    }

    if (input.k[INPUT_MB_LEFT].pressed)
    {
        if (hit)
        {
            select(disp, hit);
        }
        else
        {
            deselect();
        }
    }
}

void EditSelect::render(Renderer &renderer, Dispatcher &disp,
                        GenResources &gen_resources)
{
    if (has_hover)
    {
        genobj_render_object(
            renderer, gen_resources,
            genmesh_generate_bounds(hover_bounds, Color::hex(0xFFFFFF88)));
    }

    if (Object *obj = selected(disp))
    {
        genobj_render_object(
            renderer, gen_resources,
            genmesh_generate_bounds(disp.world.current->object_bounds(*obj),
                                    Color::hex(0x33AAFFFF)));
    }
}
