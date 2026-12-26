#include "generator.hpp"
#include <cassert>

void GeneratedObject::push(GeneratedObjectComponent component)
{
    assert(num_components < COMPONENT_COUNT);
    components[num_components++] = component;
}

void GeneratedObject::push_colored_box(Box3 box, Color color, bool shaded)
{
    GeneratedObjectComponent component = {};
    component.box = box;
    component.color = color;
    component.shaded = shaded;

    push(component);
}

void GeneratedObject::push_window_box(Box3 box)
{
    GeneratedObjectComponent component = {};
    component.box = box;
    component.color = Color::hex(0xFFFFFFFF);
    component.window = true;

    push(component);
}

void GeneratedObject::push_model(const char *model, Vector3 position,
                                 Color color, float scale)
{
    GeneratedObjectComponent component = {};
    component.model = model;
    component.position = position;
    component.scale = scale;
    component.color = color;

    push(component);
}

void GeneratedObject::swing_last(Vector3 pivot, float angle)
{
    assert(num_components > 0);
    components[num_components - 1].pivot = pivot;
    components[num_components - 1].swing = angle;
}

void GeneratedObject::light_last(Color night_color)
{
    assert(num_components > 0);
    components[num_components - 1].night_color = night_color;
}

void GeneratedObject::tilt_last(Vector3 pivot, float angle)
{
    assert(num_components > 0);
    components[num_components - 1].pivot = pivot;
    components[num_components - 1].tilt = angle;
}
