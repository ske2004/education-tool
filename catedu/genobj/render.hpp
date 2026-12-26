#pragma once
#include "catedu/rendering/3d/pbr.hpp"
#include "generator.hpp"

struct ResourceSpec;

struct GenResources
{
    Model box;
    Model box_shaded;
    Model box_window;
    // Magenta checker cube for props with an unknown ID.
    Model box_invalid;
    // Red outline cube marking a tile that can't be placed on.
    Model selector;
    Model grass_floor;
    ResourceSpec *spec;
};

// One model instance that a generated object or prop is drawn with.
struct GenDraw
{
    const Model *model;
    // The model's name in the resource spec.
    const char *model_name;
    Matrix4 matrix;
    Vector4 color;
    // Shines at night, see `glow_strength`.
    bool glow;
    // The color it changes to and shines in at night, if it isn't transparent.
    Vector4 night_color;
    // Replaces the surfaces of the model when it isn't plain.
    Surface surface;
};

// Receives the model instances that make up an object, so the same
// description of the world can be both rendered and exported.
struct GenSink
{
    void (*draw)(void *user, const GenDraw &draw);
    void *user;
};

// A sink that draws every instance it receives with the renderer.
struct GenRenderSink
{
    Renderer *renderer;
    float time_of_day;
    // How much of the shading to leave out, from 0 to 1.
    float lightness;
    // Rooms are lit by lamps from the side of the camera, at any time of day.
    bool indoors;

    GenSink sink();
};

// The direction the sunlight travels in. The sun rises at 6:00, is highest at
// 12:00 and sets at 18:00. At night it's moonlight, which is highest at 0:00.
Vector3 sun_light_direction(float time_of_day);

// The light that casts shadows in a place, and how dark they are
Vector4 sky_color(float time_of_day);

Atmosphere find_atmosphere(bool indoors, float time_of_day);

// How brightly lamps shine: 0 by day, 1 at night, and in between at dusk and
// dawn.
float glow_strength(float time_of_day);

void genobj_emit_object(GenSink sink, const GenResources &resources,
                        const GeneratedObject &object,
                        Matrix4 matrix = Matrix4::identity());

// `spin` is how far a globe is turned, in degrees. Props that
// are `in_use` are drawn without their idle part.
void genobj_emit_prop(GenSink sink, const GenResources &resources,
                      const char *id, Matrix4 matrix = Matrix4::identity(),
                      float spin = 0, bool in_use = false);

void genobj_render_object(Renderer &renderer, const GenResources &resources,
                          const GeneratedObject &object,
                          Matrix4 matrix = Matrix4::identity(), float time_of_day = 12.0f);

void genobj_render_model(Renderer &renderer, const Model &model,
                         Matrix4 matrix, float time_of_day = 12.0f);

void genobj_render_prop(Renderer &renderer, const GenResources &resources,
                        const char *id, Matrix4 matrix = Matrix4::identity(),
                        float time_of_day = 12.0f);
