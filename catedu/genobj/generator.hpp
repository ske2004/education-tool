#pragma once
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
    Vector3 pivot;
};

struct GeneratedObject
{
    GeneratedObjectComponent components[COMPONENT_COUNT];
    size_t num_components;

    void push(GeneratedObjectComponent);
    void push_colored_box(Box3 box, Color color, bool shaded = false);
    void push_window_box(Box3 box);
    // Swings the last box forward, to +Z when it hangs down from the pivot.
    void swing_last(Vector3 pivot, float angle);
};
