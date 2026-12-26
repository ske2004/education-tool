#pragma once
#include "catedu/rendering/surface.hpp"
#include "catedu/core/math/math.hpp"
#include "catedu/rendering/color.hpp"

enum
{
    COMPONENT_COUNT = 128
};

struct GeneratedObjectComponent
{
    Box3 box;
    Color color;
    bool shaded;
    bool window;
    // The box is turned around the X axis through `pivot`, in radians.
    float swing;
    // Then it's turned around the Z axis through `pivot`, in radians. Its +X
    // side goes up when it's positive.
    float tilt;
    Vector3 pivot;
    // Drawn with this model at `position` when set, and not as a box.
    const char *model;
    Vector3 position;
    float scale;
    // Changes to this color at night and shines, unless it's transparent.
    Color night_color;
    // What it's made of, or plain to keep the surfaces of its model
    Surface surface;
};

struct GeneratedObject
{
    GeneratedObjectComponent components[COMPONENT_COUNT];
    size_t num_components;

    void push(GeneratedObjectComponent);
    void push_colored_box(Box3 box, Color color, bool shaded = false);
    void push_window_box(Box3 box);
    void push_model(const char *model, Vector3 position,
                    Color color = Color::hex(0xFFFFFFFF), float scale = 1);
    // Swings the last component forward, to +Z when it hangs down from the pivot.
    void swing_last(Vector3 pivot, float angle);
    // Makes the last component shine in this color at night.
    void light_last(Color night_color);
    // Makes all plain components of this color of a material.
    void cover(Color color, Surface surface);
    // Raises the +X side of the last component.
    void tilt_last(Vector3 pivot, float angle);
};
