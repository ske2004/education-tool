#include "render.hpp"
#include "globe.hpp"
#include "prop.hpp"
#include "catedu/rendering/resource_spec.hpp"
#include <math.h>
#include <string.h>
static Matrix4 box_to_matrix(Box3 box)
{
    Vector3 min = box.min;
    Vector3 max = box.max;

    return Matrix4::translate((min + max) * 0.5f) * Matrix4::scale_v(max - min);
}

Vector3 sun_light_direction(float time_of_day)
{
    float angle = (time_of_day - 6.0f) / 12.0f * 3.14159265f;
    return {-cosf(angle), -fabsf(sinf(angle)), 0.5f};
}

// 0 at midnight and 1 at noon.
static float day_intensity_at(float time_of_day)
{
    float angle = time_of_day / 24.0f * 3.14159265f * 2.0f;
    return sinf(angle - 3.14159265f / 2.0f) * 0.5f + 0.5f;
}

float glow_strength(float time_of_day)
{
    // Lamps start to light up at 16:00 and are fully lit at 18:00.
    float strength = 3.0f - 4.0f * day_intensity_at(time_of_day);
    return fminf(fmaxf(strength, 0.0f), 1.0f);
}

static void apply_lighting(Params &params, float time_of_day)
{
    params.light_dir = sun_light_direction(time_of_day);
    
    float day_intensity = day_intensity_at(time_of_day);
    
    Vector4 day_light = {0.9f, 0.9f, 0.8f, 1.0f};
    Vector4 day_ambient = {0.6f, 0.6f, 0.8f, 1.0f};
    Vector4 night_light = {0.1f, 0.2f, 0.4f, 1.0f};
    // Bright enough to find the way at night.
    Vector4 night_ambient = {0.3f, 0.35f, 0.55f, 1.0f};
    Vector4 sunset_light = {1.0f, 0.5f, 0.2f, 1.0f};
    Vector4 sunset_ambient = {0.55f, 0.45f, 0.5f, 1.0f};
    
    if (day_intensity > 0.5f) {
        float f = (day_intensity - 0.5f) * 2.0f;
        params.light_color = {
            sunset_light.x + (day_light.x - sunset_light.x) * f,
            sunset_light.y + (day_light.y - sunset_light.y) * f,
            sunset_light.z + (day_light.z - sunset_light.z) * f, 1.0f};
        params.ambient_color = {
            sunset_ambient.x + (day_ambient.x - sunset_ambient.x) * f,
            sunset_ambient.y + (day_ambient.y - sunset_ambient.y) * f,
            sunset_ambient.z + (day_ambient.z - sunset_ambient.z) * f, 1.0f};
    } else {
        float f = day_intensity * 2.0f;
        params.light_color = {
            night_light.x + (sunset_light.x - night_light.x) * f,
            night_light.y + (sunset_light.y - night_light.y) * f,
            night_light.z + (sunset_light.z - night_light.z) * f, 1.0f};
        params.ambient_color = {
            night_ambient.x + (sunset_ambient.x - night_ambient.x) * f,
            night_ambient.y + (sunset_ambient.y - night_ambient.y) * f,
            night_ambient.z + (sunset_ambient.z - night_ambient.z) * f, 1.0f};
    }
}

#define ROOM_LIGHT_DIRECTION Vector3{-0.45f, -1.0f, -0.75f}

// Lamps keep rooms bright. It's a bit warmer and darker at night.
static void apply_room_lighting(Params &params, float time_of_day)
{
    float night = glow_strength(time_of_day);
    params.light_dir = ROOM_LIGHT_DIRECTION;
    params.light_color = lerp(Vector4{0.62f, 0.6f, 0.55f, 1},
                              Vector4{0.62f, 0.5f, 0.34f, 1}, night);
    params.ambient_color = lerp(Vector4{0.5f, 0.49f, 0.5f, 1},
                                Vector4{0.38f, 0.34f, 0.36f, 1}, night);
}

Vector4 sky_color(float time_of_day)
{
    const Vector4 day = {0.5f, 0.7f, 1, 1}, sunset = {0.8f, 0.4f, 0.2f, 1},
                  night = {0.02f, 0.05f, 0.1f, 1};
    float brightness = day_intensity_at(time_of_day) * 2;
    return brightness > 1 ? lerp(sunset, day, brightness - 1)
                          : lerp(night, sunset, brightness);
}

Atmosphere find_atmosphere(bool indoors, float time_of_day)
{
    if (indoors)
    {
        return {ROOM_LIGHT_DIRECTION, 0.5f, {0.85f, 0.85f, 0.8f, 1}, true};
    }
    // When the sun is low, its shadows would reach over the whole town.
    Vector3 light = vector3_normalize(sun_light_direction(time_of_day));
    float shadows = clamp((-light.y - 0.15f) / 0.2f, 0.0f, 1.0f);
    return {light, shadows * 0.9f, sky_color(time_of_day), true};
}

static void render_draw(void *user, const GenDraw &draw)
{
    GenRenderSink *render = (GenRenderSink *)user;

    Params vs_params = {};
    vs_params.color_mul = draw.color;
    vs_params.model = draw.matrix;
    vs_params.surface = draw.surface;
    vs_params.lightness = draw.glow ? glow_strength(render->time_of_day)
                                   : render->lightness;
    if (render->indoors)
    {
        apply_room_lighting(vs_params, render->time_of_day);
    }
    else
    {
        apply_lighting(vs_params, render->time_of_day);
    }
    if (draw.night_color.w > 0)
    {
        float night = glow_strength(render->time_of_day);
        vs_params.color_mul = lerp(draw.color, draw.night_color, night);
        vs_params.lightness = max(vs_params.lightness, night);
    }

    render->renderer->render_model(*draw.model, vs_params);
}

GenSink GenRenderSink::sink()
{
    return {render_draw, this};
}

void genobj_emit_object(GenSink sink, const GenResources &resources,
                        const GeneratedObject &object, Matrix4 matrix)
{
    for (size_t i = 0; i < object.num_components; i++)
    {
        const GeneratedObjectComponent &component = object.components[i];

        Matrix4 box = component.model ? Matrix4::translate(component.position) *
                                            Matrix4::scale(component.scale)
                                      : box_to_matrix(component.box);
        if (component.swing != 0 || component.tilt != 0)
        {
            box = Matrix4::translate(component.pivot) *
                  Matrix4::rotate_z(-component.tilt) *
                  Matrix4::rotate_x(component.swing) *
                  Matrix4::translate(component.pivot * -1.0f) * box;
        }

        GenDraw draw = {&resources.box, "cube", matrix * box,
                        component.color.to_vector4()};
        draw.night_color = component.night_color.to_vector4();
        draw.surface = component.surface;
        if (component.model)
        {
            TableId id = resources.spec->find_model_by_name(component.model);
            draw.model = &resources.spec->models.get_assert(id).model;
            draw.model_name = component.model;
        }
        else if (component.window)
        {
            draw.model = &resources.box_window;
            draw.model_name = "cube_window";
        }
        else if (component.shaded)
        {
            draw.model = &resources.box_shaded;
            draw.model_name = "cube_shaded";
        }

        sink.draw(sink.user, draw);
    }
}

void genobj_emit_prop(GenSink sink, const GenResources &resources,
                      const char *id, Matrix4 matrix, float spin,
                      bool in_use)
{
    if (const PropModel *prop = find_prop_model(id))
    {
        for (const char *name : {prop->id, prop->glow_id, prop->ball_id,
                                 in_use ? nullptr : prop->idle_id})
        {
            if (!name)
            {
                continue;
            }

            Matrix4 part = name == prop->ball_id
                               ? globe_ball_matrix(spin)
                               : Matrix4::translate({0, prop->y_offset, 0});
            TableId model_id = resources.spec->find_model_by_name(name);
            sink.draw(sink.user,
                      {&resources.spec->models.get_assert(model_id).model, name,
                       matrix * part, {1, 1, 1, 1},
                       name == prop->glow_id});
        }
    }
    else if (id == nullptr || id[0] == 0 || strcmp(id, "prop") == 0)
    {
        genobj_emit_object(sink, resources, genmesh_generate_prop(), matrix);
    }
    else
    {
        sink.draw(sink.user, {&resources.box_invalid, "invalid",
                              matrix * Matrix4::translate({0, 0.4f, 0}) *
                                  Matrix4::scale(0.8f),
                              {1, 1, 1, 1}});
    }
}

void genobj_render_object(Renderer &renderer, const GenResources &resources,
                          const GeneratedObject &object, Matrix4 matrix, float time_of_day)
{
    GenRenderSink render = {&renderer, time_of_day};
    genobj_emit_object(render.sink(), resources, object, matrix);
}

void genobj_render_model(Renderer &renderer, const Model &model,
                         Matrix4 matrix, float time_of_day)
{
    GenRenderSink render = {&renderer, time_of_day};
    render_draw(&render, {&model, nullptr, matrix, {1, 1, 1, 1}});
}

void genobj_render_prop(Renderer &renderer, const GenResources &resources,
                        const char *id, Matrix4 matrix, float time_of_day)
{
    GenRenderSink render = {&renderer, time_of_day};
    genobj_emit_prop(render.sink(), resources, id, matrix);
}
