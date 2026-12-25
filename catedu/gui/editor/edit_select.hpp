#pragma once

#include "catedu/genobj/render.hpp"
#include "catedu/gui/editor/dispatcher.hpp"
#include "catedu/ui/user.hpp"

// Selects a placed object by raycasting from the mouse into the scene.
//
// The selection is stored by value (type and position) rather than as a
// pointer, because undo/redo frees and reallocates objects.
struct EditSelect
{
    bool has_hover;
    RectI hover_bounds;

    bool has_selection;
    Place *selected_place;
    Object::Type selected_type;
    float selected_x, selected_y;

    // Returns the selected object, or null if it no longer exists.
    Object *selected(Dispatcher &disp);
    void select(Dispatcher &disp, Object *obj);
    void deselect();

    void update(Dispatcher &disp, Input &input, Camera &camera,
                Vector2 viewport);
    void render(Renderer &renderer, Dispatcher &disp,
                GenResources &gen_resources);
};

// Returns the object under the mouse closest to the camera, or null.
Object *raycast_object(Place &place, Ray3 ray);
