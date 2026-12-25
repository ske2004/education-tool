#include "pbr.hpp"
#include "catedu/shaders.hxx"
#include "sokol/sokol_app.h"
#include <cstring>
#include <sokol/sokol_glue.h>
#include <stdio.h>

static void init_pipelines(sg_shader shader, sg_pipeline &pipeline,
                           sg_pipeline &offscreen_pipeline)
{
    sg_pipeline_desc desc = {};

    desc.layout.buffers[0].stride = sizeof(float) * 8;
    desc.layout.buffers[1].stride = sizeof(ModelInstance);
    desc.layout.buffers[1].step_func = SG_VERTEXSTEP_PER_INSTANCE;
    // Vertex data
    desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3; // position
    desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT3; // normal
    desc.layout.attrs[2].format = SG_VERTEXFORMAT_FLOAT2; // UV
    desc.layout.attrs[1].offset = sizeof(float) * 3;
    desc.layout.attrs[2].offset = sizeof(float) * 6;
    // Instance data, the columns of the model matrix and then the color
    for (int i = 0; i < 5; i++)
    {
        desc.layout.attrs[3 + i].format = SG_VERTEXFORMAT_FLOAT4;
        desc.layout.attrs[3 + i].buffer_index = 1;
        desc.layout.attrs[3 + i].offset = sizeof(float) * 4 * i;
    }

    desc.colors[0].blend.enabled = true;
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

    sg_pipeline_desc offscreen_desc = desc;
    offscreen_desc.label = "pbr-offscreen-pipeline";
    offscreen_desc.colors[0].pixel_format = SG_PIXELFORMAT_RGBA8;
    offscreen_desc.depth.pixel_format = SG_PIXELFORMAT_DEPTH;

    pipeline = sg_make_pipeline(desc);
    offscreen_pipeline = sg_make_pipeline(offscreen_desc);
}

static sg_pass_action init_pass_action()
{
    sg_pass_action result = {};

    result.colors[0].load_action = SG_LOADACTION_CLEAR;
    result.colors[0].store_action = SG_STOREACTION_STORE;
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
    init_pipelines(result.shader, result.pipeline, result.offscreen_pipeline);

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
    sg_destroy_buffer(instance_buffer);
    sg_destroy_pipeline(offscreen_pipeline);
    sg_destroy_pipeline(pipeline);
    sg_destroy_shader(shader);
}

void Renderer::begin_pass()
{
    if (camera.aspect < 0.01f)
    {
        fprintf(stderr, "WARNING: Camera aspect ratio is too small, clamping\n");
        camera.aspect = 0.01f;
    }

    sg_pass pass = {0};
    pass.action = this->pass_action;
    pass.swapchain = sglue_swapchain();
    sg_begin_pass(&pass);

    sg_apply_pipeline(pipeline);
}

void Renderer::begin_pass_offscreen(sg_pass_action pa, sg_attachments att)
{
    if (camera.aspect < 0.01f)
    {
        fprintf(stderr, "WARNING: Camera aspect ratio is too small, clamping\n");
        camera.aspect = 0.01f;
    }

    sg_pass pass = {0};
    pass.action = pa;
    pass.attachments = att;
    sg_begin_pass(&pass);

    sg_apply_pipeline(offscreen_pipeline);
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

    batch->instances.push({params.model, params.color_mul});
}

void Renderer::draw_queue(ModelQueue &queue)
{
    for (size_t i = 0; i < queue.used; i++)
    {
        ModelBatch &batch = queue.batches[i];

        sg_range data = {batch.instances.values,
                         batch.instances.count * sizeof(ModelInstance)};
        if (sg_query_buffer_will_overflow(instance_buffer, data.size))
        {
            // The buffer holds the instances of a whole frame. The old one
            // stays alive until the GPU is done with it.
            sg_destroy_buffer(instance_buffer);
            while (instance_buffer_size < data.size)
            {
                instance_buffer_size *= 2;
            }
            instance_buffer_size *= 2;
            instance_buffer = make_instance_buffer(instance_buffer_size);
        }

        sg_bindings bindings = {};
        bindings.vertex_buffers[0] = batch.model.vertex_buffer;
        bindings.vertex_buffers[1] = instance_buffer;
        bindings.vertex_buffer_offsets[1] =
            sg_append_buffer(instance_buffer, &data);
        bindings.index_buffer = batch.model.index_buffer;
        bindings.fs.images[0] = batch.model.texture.sysid_texture;
        bindings.fs.samplers[0] = batch.model.texture.sysid_sampler;
        sg_apply_bindings(bindings);

        pbr_vs_params_t vs_params = {};
        vs_params.viewproj = this->camera.vp;
        vs_params.light_color = batch.params.light_color;
        vs_params.ambient_color = batch.params.ambient_color;
        vs_params.light_dir = batch.params.light_dir;
        vs_params.lightness = batch.params.lightness;
        sg_apply_uniforms(SG_SHADERSTAGE_VS, SLOT_pbr_vs_params,
                          SG_RANGE(vs_params));

        sg_draw(0, batch.model.index_count, batch.instances.count);
    }

    queue.used = 0;
}

void Renderer::end_pass()
{
    draw_queue(solid);
    draw_queue(transparent);
    sg_end_pass();
}
