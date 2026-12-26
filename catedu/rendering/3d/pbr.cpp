#include "pbr.hpp"
#include "catedu/shaders.hxx"
#include "sokol/sokol_app.h"
#include <cstring>
#include <math.h>
#include <sokol/sokol_glue.h>
#include <stdio.h>

#define SHADOW_MAP_SIZE 2048
// How far from the middle of the shadows something can still cast one
#define SHADOW_DEPTH 90.0f

// The part of the world that the shadow map covers
struct ShadowView
{
    // From the world to where it's drawn, and to where it's read
    Matrix4 draw, read;
    float texel_size;
};

static sg_pipeline init_pipeline(sg_shader shader, bool blend)
{
    sg_pipeline_desc desc = {};

    desc.layout.buffers[0].stride = sizeof(float) * MODEL_VERTEX_FLOATS;
    desc.layout.buffers[1].stride = sizeof(ModelInstance);
    desc.layout.buffers[1].step_func = SG_VERTEXSTEP_PER_INSTANCE;
    // Vertex data
    desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3; // position
    desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT3; // normal
    desc.layout.attrs[2].format = SG_VERTEXFORMAT_FLOAT2; // UV
    desc.layout.attrs[1].offset = sizeof(float) * 3;
    desc.layout.attrs[2].offset = sizeof(float) * 6;
    desc.layout.attrs[3].format = SG_VERTEXFORMAT_FLOAT; // surface
    desc.layout.attrs[3].offset = sizeof(float) * 8;
    // Instance data, the columns of the model matrix, the color, the surface
    for (int i = 0; i < 6; i++)
    {
        desc.layout.attrs[4 + i].format =
            i == 5 ? SG_VERTEXFORMAT_FLOAT : SG_VERTEXFORMAT_FLOAT4;
        desc.layout.attrs[4 + i].buffer_index = 1;
        desc.layout.attrs[4 + i].offset = sizeof(float) * 4 * i;
    }

    desc.colors[0].blend.enabled = blend;
    desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
    desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    desc.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
    desc.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ZERO;
    desc.shader = shader;
    desc.index_type = SG_INDEXTYPE_UINT16;
    desc.cull_mode = SG_CULLMODE_BACK;

    desc.depth.write_enabled = true;
    desc.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;

    desc.label = "pbr-pipeline";

    desc.colors[0].pixel_format = SG_PIXELFORMAT_RGBA8;
    desc.depth.pixel_format = SG_PIXELFORMAT_DEPTH;
    desc.sample_count = RENDER_SAMPLES;

    return sg_make_pipeline(desc);
}

#define NOISE_SIZE 256

static void init_noise(Renderer &renderer)
{
    static uint8_t values[NOISE_SIZE * NOISE_SIZE];
    uint32_t seed = 7;
    for (uint8_t &value : values)
    {
        seed = seed * 1664525u + 1013904223u;
        value = seed >> 24;
    }
    sg_image_desc image = {};
    image.width = image.height = NOISE_SIZE;
    image.pixel_format = SG_PIXELFORMAT_R8;
    image.data.subimage[0][0] = SG_RANGE(values);
    image.label = "noise-map";
    renderer.noise_map = sg_make_image(image);

    sg_sampler_desc sampler = {};
    sampler.min_filter = SG_FILTER_LINEAR;
    sampler.mag_filter = SG_FILTER_LINEAR;
    sampler.label = "noise-sampler";
    renderer.noise_sampler = sg_make_sampler(sampler);
}

static void init_copy(Renderer &renderer)
{
    renderer.copy_shader =
        sg_make_shader(copy_prog_shader_desc(sg_query_backend()));
    sg_pipeline_desc desc = {};
    desc.shader = renderer.copy_shader;
    desc.label = "copy-pipeline";
    renderer.copy_pipeline = sg_make_pipeline(desc);

    sg_sampler_desc sampler = {};
    sampler.wrap_u = SG_WRAP_CLAMP_TO_EDGE;
    sampler.wrap_v = SG_WRAP_CLAMP_TO_EDGE;
    sampler.label = "copy-sampler";
    renderer.copy_sampler = sg_make_sampler(sampler);
}

static void init_shadows(Renderer &renderer)
{
    sg_image_desc image = {};
    image.render_target = true;
    image.width = image.height = SHADOW_MAP_SIZE;
    image.pixel_format = SG_PIXELFORMAT_DEPTH;
    image.sample_count = 1;
    image.label = "shadow-map";
    renderer.shadow_map = sg_make_image(image);

    sg_sampler_desc sampler = {};
    sampler.min_filter = SG_FILTER_LINEAR;
    sampler.mag_filter = SG_FILTER_LINEAR;
    sampler.wrap_u = SG_WRAP_CLAMP_TO_EDGE;
    sampler.wrap_v = SG_WRAP_CLAMP_TO_EDGE;
    sampler.compare = SG_COMPAREFUNC_LESS_EQUAL;
    sampler.label = "shadow-sampler";
    renderer.shadow_sampler = sg_make_sampler(sampler);

    sg_attachments_desc attachments = {};
    attachments.depth_stencil.image = renderer.shadow_map;
    renderer.shadow_attachments = sg_make_attachments(attachments);

    renderer.shadow_shader =
        sg_make_shader(shadow_prog_shader_desc(sg_query_backend()));
    sg_pipeline_desc desc = {};
    desc.layout.buffers[0].stride = sizeof(float) * MODEL_VERTEX_FLOATS;
    desc.layout.buffers[1].stride = sizeof(ModelInstance);
    desc.layout.buffers[1].step_func = SG_VERTEXSTEP_PER_INSTANCE;
    desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3;
    for (int i = 0; i < 4; i++)
    {
        desc.layout.attrs[1 + i].format = SG_VERTEXFORMAT_FLOAT4;
        desc.layout.attrs[1 + i].buffer_index = 1;
        desc.layout.attrs[1 + i].offset = sizeof(float) * 4 * i;
    }
    desc.shader = renderer.shadow_shader;
    desc.index_type = SG_INDEXTYPE_UINT16;
    desc.cull_mode = SG_CULLMODE_NONE;
    desc.sample_count = 1;
    desc.colors[0].pixel_format = SG_PIXELFORMAT_NONE;
    desc.depth.pixel_format = SG_PIXELFORMAT_DEPTH;
    desc.depth.write_enabled = true;
    desc.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
    desc.depth.bias = 1;
    desc.depth.bias_slope_scale = 1.5f;
    desc.label = "shadow-pipeline";
    renderer.shadow_pipeline = sg_make_pipeline(desc);
}

static sg_pass_action init_pass_action()
{
    sg_pass_action result = {};

    result.colors[0].load_action = SG_LOADACTION_CLEAR;
    // The samples aren't needed after they're added up.
    result.colors[0].store_action = SG_STOREACTION_DONTCARE;
    result.colors[0].clear_value = {0.2f, 0.2f, 0.7f, 1.0f};

    return result;
}

static sg_buffer make_instance_buffer(size_t size)
{
    sg_buffer_desc desc = {};
    desc.size = size;
    desc.usage = SG_USAGE_STREAM;
    desc.label = "pbr-instance-buf";
    return sg_make_buffer(desc);
}

Renderer Renderer::init()
{
    Renderer result = {};

    result.pass_action = init_pass_action();
    result.instance_buffer_size = 4096 * sizeof(ModelInstance);
    result.instance_buffer = make_instance_buffer(result.instance_buffer_size);
    result.shader = sg_make_shader(pbr_prog_shader_desc(sg_query_backend()));
    result.solid_pipeline = init_pipeline(result.shader, false);
    result.transparent_pipeline = init_pipeline(result.shader, true);
    init_shadows(result);
    init_copy(result);
    init_noise(result);

    return result;
}

void Renderer::deinit()
{
    for (ModelQueue *queue : {&solid, &transparent})
    {
        for (auto &batch : iter(queue->batches))
        {
            batch.instances.deinit();
        }
        queue->batches.deinit();
    }
    sg_destroy_pipeline(shadow_pipeline);
    sg_destroy_shader(shadow_shader);
    sg_destroy_attachments(shadow_attachments);
    sg_destroy_sampler(shadow_sampler);
    sg_destroy_image(shadow_map);
    sg_destroy_buffer(instance_buffer);
    if (scene_width > 0)
    {
        sg_destroy_attachments(scene_attachments);
        sg_destroy_image(scene_samples);
        sg_destroy_image(scene);
        sg_destroy_image(scene_depth);
    }
    sg_destroy_sampler(noise_sampler);
    sg_destroy_image(noise_map);
    sg_destroy_sampler(copy_sampler);
    sg_destroy_pipeline(copy_pipeline);
    sg_destroy_shader(copy_shader);
    sg_destroy_pipeline(solid_pipeline);
    sg_destroy_pipeline(transparent_pipeline);
    sg_destroy_shader(shader);
}

void Renderer::resize_scene(int width, int height)
{
    if (width == scene_width && height == scene_height)
    {
        return;
    }
    if (scene_width > 0)
    {
        sg_destroy_attachments(scene_attachments);
        sg_destroy_image(scene_samples);
        sg_destroy_image(scene);
        sg_destroy_image(scene_depth);
    }
    scene_width = width;
    scene_height = height;

    sg_image_desc image = {};
    image.render_target = true;
    image.width = width;
    image.height = height;
    image.pixel_format = SG_PIXELFORMAT_RGBA8;
    image.sample_count = 1;
    image.label = "scene";
    scene = sg_make_image(image);
    image.sample_count = RENDER_SAMPLES;
    image.label = "scene-samples";
    scene_samples = sg_make_image(image);
    image.pixel_format = SG_PIXELFORMAT_DEPTH;
    image.label = "scene-depth";
    scene_depth = sg_make_image(image);

    sg_attachments_desc attachments = {};
    attachments.colors[0].image = scene_samples;
    attachments.resolves[0].image = scene;
    attachments.depth_stencil.image = scene_depth;
    scene_attachments = sg_make_attachments(attachments);
}

void Renderer::copy_to_screen()
{
    sg_pass pass = {};
    pass.action.colors[0].load_action = SG_LOADACTION_DONTCARE;
    pass.action.colors[0].store_action = SG_STOREACTION_STORE;
    pass.swapchain = sglue_swapchain();
    sg_begin_pass(&pass);
    sg_apply_pipeline(copy_pipeline);
    sg_bindings bindings = {};
    bindings.fs.images[SLOT_picture] = scene;
    bindings.fs.samplers[SLOT_picture_sampler] = copy_sampler;
    sg_apply_bindings(bindings);
    copy_vs_params_t params = {};
    params.flip.y = sg_query_features().origin_top_left ? -1.0f : 1.0f;
    sg_apply_uniforms(SG_SHADERSTAGE_VS, SLOT_copy_vs_params,
                      SG_RANGE(params));
    sg_draw(0, 3, 1);
    sg_end_pass();
}

void Renderer::start(sg_pass pass)
{
    if (camera.aspect < 0.01f)
    {
        fprintf(stderr, "WARNING: Camera aspect ratio is too small, clamping\n");
        camera.aspect = 0.01f;
    }

    this->pass = pass;
    this->atmosphere = {{0, -1, 0}, 0, {0.5f, 0.7f, 1, 1}, false};
}

void Renderer::begin_pass()
{
    sg_pass pass = {};
    pass.action = this->pass_action;
    resize_scene(max(sapp_width(), 1), max(sapp_height(), 1));
    pass.attachments = scene_attachments;
    to_screen = true;
    start(pass);
}

void Renderer::begin_pass_offscreen(sg_pass_action pa, sg_attachments att)
{
    sg_pass pass = {};
    pass.action = pa;
    pass.attachments = att;
    to_screen = false;
    start(pass);
}

static bool can_share_batch(const ModelBatch &batch, const Model &model,
                            const Params &params)
{
    const Params &p = batch.params;
    return batch.model.vertex_buffer.id == model.vertex_buffer.id &&
           batch.model.texture.sysid_texture.id ==
               model.texture.sysid_texture.id &&
           p.lightness == params.lightness &&
           memcmp(&p.light_color, &params.light_color, sizeof(Vector4)) == 0 &&
           memcmp(&p.ambient_color, &params.ambient_color, sizeof(Vector4)) ==
               0 &&
           memcmp(&p.light_dir, &params.light_dir, sizeof(Vector3)) == 0;
}

void Renderer::render_model(const Model &model, Params params)
{
    bool see_through =
        model.texture.transparent || params.color_mul.w < 1.0f;
    ModelQueue &queue = see_through ? transparent : solid;
    ModelBatch *batch = nullptr;

    // Transparent models can only join the last batch, to keep their order.
    size_t oldest = see_through && queue.used ? queue.used - 1 : 0;
    for (size_t i = queue.used; i > oldest && !batch; i--)
    {
        if (can_share_batch(queue.batches[i - 1], model, params))
        {
            batch = &queue.batches[i - 1];
        }
    }

    if (!batch)
    {
        if (queue.used == queue.batches.count)
        {
            queue.batches.push({});
        }
        batch = &queue.batches[queue.used++];
        batch->model = model;
        batch->params = params;
        batch->instances.count = 0;
    }

    batch->instances.push({params.model, params.color_mul, (float)params.surface});
}

void Renderer::upload_instances()
{
    size_t size = 0;
    for (ModelQueue *queue : {&solid, &transparent})
    {
        for (size_t i = 0; i < queue->used; i++)
        {
            size += queue->batches[i].instances.count * sizeof(ModelInstance);
        }
    }
    if (sg_query_buffer_will_overflow(instance_buffer, size))
    {
        // The buffer holds the instances of a whole frame. The old one stays
        // alive until the GPU is done with it.
        sg_destroy_buffer(instance_buffer);
        while (instance_buffer_size < size)
        {
            instance_buffer_size *= 2;
        }
        instance_buffer_size *= 2;
        instance_buffer = make_instance_buffer(instance_buffer_size);
    }

    for (ModelQueue *queue : {&solid, &transparent})
    {
        for (size_t i = 0; i < queue->used; i++)
        {
            ModelBatch &batch = queue->batches[i];
            sg_range data = {batch.instances.values,
                             batch.instances.count * sizeof(ModelInstance)};
            batch.offset = sg_append_buffer(instance_buffer, &data);
        }
    }
}

static ShadowView find_shadow_view(Camera &camera, Vector3 light_dir)
{
    // Around what the camera looks at on the ground
    Vector3 forward = vector3_normalize(camera.ray().direction);
    float distance = 60;
    if (forward.y < -0.05f)
    {
        distance = clamp(camera.position.y / -forward.y, 8.0f, 60.0f);
    }
    // Sizes come in steps, or the shadows would shake when the camera zooms.
    float radius = powf(1.25f, ceilf(logf(distance * 1.3f) / logf(1.25f)));
    Vector3 middle = camera.position + forward * distance;
    middle += Vector3{forward.x, 0, forward.z} * (distance * 0.35f);
    middle.y = 0;

    Vector3 z = vector3_normalize(light_dir);
    Vector3 up = fabsf(z.y) > 0.99f ? Vector3{0, 0, 1} : Vector3{0, 1, 0};
    Vector3 x = vector3_normalize(vector3_cross(z, up));
    Vector3 y = vector3_cross(x, z);

    // Moves by whole texels, which keeps the edges of the shadows still.
    float texel = 2 * radius / SHADOW_MAP_SIZE;
    float at_x = floorf(vector3_dot(x, middle) / texel) * texel;
    float at_y = floorf(vector3_dot(y, middle) / texel) * texel;
    float at_z = vector3_dot(z, middle);

    // Columns. The depth goes from 0 to 1, which every backend can draw.
    float s = 1 / radius, d = 0.5f / SHADOW_DEPTH;
    Matrix4 draw = {x.x * s, y.x * s, z.x * d, 0,
                    x.y * s, y.y * s, z.y * d, 0,
                    x.z * s, y.z * s, z.z * d, 0,
                    -at_x * s, -at_y * s, 0.5f - at_z * d, 1};
    bool top_left = sg_query_features().origin_top_left;
    sg_backend backend = sg_query_backend();
    // OpenGL keeps the depths from -1 to 1 as 0 to 1.
    bool gl = backend == SG_BACKEND_GLCORE || backend == SG_BACKEND_GLES3;
    Matrix4 to_texture = {0.5f, 0, 0, 0,
                          0, top_left ? -0.5f : 0.5f, 0, 0,
                          0, 0, gl ? 0.5f : 1.0f, 0,
                          0.5f, 0.5f, gl ? 0.5f : 0.0f, 1};
    return {draw, to_texture * draw, texel};
}

void Renderer::draw_shadows(Matrix4 light)
{
    sg_pass pass = {};
    pass.attachments = shadow_attachments;
    pass.action.depth.load_action = SG_LOADACTION_CLEAR;
    pass.action.depth.store_action = SG_STOREACTION_STORE;
    pass.action.depth.clear_value = 1;
    sg_begin_pass(&pass);
    sg_apply_pipeline(shadow_pipeline);
    shadow_vs_params_t params = {};
    params.light_viewproj = light;
    sg_apply_uniforms(SG_SHADERSTAGE_VS, SLOT_shadow_vs_params,
                      SG_RANGE(params));

    for (size_t i = 0; i < solid.used; i++)
    {
        ModelBatch &batch = solid.batches[i];
        // The sky and lamps don't cast any.
        if (batch.params.lightness >= 0.99f)
        {
            continue;
        }
        sg_bindings bindings = {};
        bindings.vertex_buffers[0] = batch.model.vertex_buffer;
        bindings.vertex_buffers[1] = instance_buffer;
        bindings.vertex_buffer_offsets[1] = batch.offset;
        bindings.index_buffer = batch.model.index_buffer;
        sg_apply_bindings(bindings);
        sg_draw(0, batch.model.index_count, batch.instances.count);
    }
    sg_end_pass();
}

void Renderer::draw_queue(ModelQueue &queue, const ShadowView &shadow)
{
    for (size_t i = 0; i < queue.used; i++)
    {
        ModelBatch &batch = queue.batches[i];

        sg_bindings bindings = {};
        bindings.vertex_buffers[0] = batch.model.vertex_buffer;
        bindings.vertex_buffers[1] = instance_buffer;
        bindings.vertex_buffer_offsets[1] = batch.offset;
        bindings.index_buffer = batch.model.index_buffer;
        bindings.fs.images[SLOT_model_image] = batch.model.texture.sysid_texture;
        bindings.fs.samplers[SLOT_model_sampler] =
            batch.model.texture.sysid_sampler;
        bindings.fs.images[SLOT_shadow_map] = shadow_map;
        bindings.fs.samplers[SLOT_shadow_sampler] = shadow_sampler;
        bindings.fs.images[SLOT_noise_map] = noise_map;
        bindings.fs.samplers[SLOT_noise_sampler] = noise_sampler;
        sg_apply_bindings(bindings);

        pbr_vs_params_t vs_params = {};
        vs_params.viewproj = this->camera.vp;
        vs_params.wind.x = seconds;
        sg_apply_uniforms(SG_SHADERSTAGE_VS, SLOT_pbr_vs_params,
                          SG_RANGE(vs_params));

        pbr_fs_params_t fs_params = {};
        fs_params.shadow_matrix = shadow.read;
        fs_params.light_color = batch.params.light_color;
        fs_params.ambient_color = batch.params.ambient_color;
        fs_params.sky_color = atmosphere.sky_color;
        fs_params.light_dir = batch.params.light_dir;
        fs_params.lightness = batch.params.lightness;
        fs_params.eye = camera.position;
        fs_params.seconds = seconds;
        fs_params.shadow_strength = atmosphere.shadows;
        fs_params.shadow_texel = 1.0f / SHADOW_MAP_SIZE;
        fs_params.shadow_offset = shadow.texel_size * 1.5f;
        fs_params.detail = atmosphere.detail;
        sg_apply_uniforms(SG_SHADERSTAGE_FS, SLOT_pbr_fs_params,
                          SG_RANGE(fs_params));

        sg_draw(0, batch.model.index_count, batch.instances.count);
    }

    queue.used = 0;
}

void Renderer::end_pass()
{
    upload_instances();
    ShadowView shadow = find_shadow_view(camera, atmosphere.light_dir);
    if (atmosphere.shadows > 0)
    {
        draw_shadows(shadow.draw);
    }

    sg_begin_pass(&pass);
    sg_apply_pipeline(solid_pipeline);
    draw_queue(solid, shadow);
    sg_apply_pipeline(transparent_pipeline);
    draw_queue(transparent, shadow);
    sg_end_pass();

    if (to_screen)
    {
        copy_to_screen();
    }
}
