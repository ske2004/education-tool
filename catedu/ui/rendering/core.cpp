#include "core.hpp"
#include "catedu/misc/util.hpp"
#include "catedu/rendering/2d/generate_mesh.hpp"
#include "catedu/shaders.hxx"
#include <assert.h>
#include <sokol/sokol_app.h>
#include <sokol/sokol_glue.h>

#define DEFAULT_SAMPLE_COUNT 256
#define TEXT_BATCH_MAX_QUADS 4096

static UiImage generate_image_from_data(int width, int height, const void *data)
{
    return ui_image_make_from_data({(void *)data, (size_t)(width * height * 4)},
                                   {width, height});
}

// Generates 2x2 image of magenta and black
static UiImage generate_test_image()
{
    return generate_image_from_data(
        2, 2,
        "\xFF\x00\xFF\xFF\x00\x00\x00\xFF\x00\x00\x00\xFF\xFF\x00\xFF\xFF");
}

// Generates 1x1 white image
static UiImage generate_white_image()
{
    return generate_image_from_data(1, 1, "\xFF\xFF\xFF\xFF");
}

UiBuffer generate_buffer(RenderGeo geo)
{
    sg_buffer_desc vertex_buffer_desc = {};
    sg_buffer_desc index_buffer_desc = {};

    // Fill UVs
    for (size_t i = 0; i < geo.vbuf_size; i += 4)
    {
        geo.vbuf[i + 2] = 1.0 - (geo.vbuf[i + 0] + 0.5f);
        geo.vbuf[i + 3] = 1.0 - (geo.vbuf[i + 1] + 0.5f);
    }

    vertex_buffer_desc.label = "ui-buf";
    index_buffer_desc.label = "ui-buf-i";
    vertex_buffer_desc.data = {geo.vbuf, geo.vbuf_size * sizeof(float)};
    index_buffer_desc.data = {geo.ibuf, geo.ibuf_size * sizeof(uint16_t)};
    vertex_buffer_desc.type = SG_BUFFERTYPE_VERTEXBUFFER;
    index_buffer_desc.type = SG_BUFFERTYPE_INDEXBUFFER;

    UiBuffer result = {};
    result.index_buffer = sg_make_buffer(index_buffer_desc);
    result.vertex_buffer = sg_make_buffer(vertex_buffer_desc);
    result.indices = geo.ibuf_size;

    ALLOCATOR_MALLOC.free(geo.vbuf);
    ALLOCATOR_MALLOC.free(geo.ibuf);

    return result;
}

static sg_buffer make_text_vertex_buffer(size_t size)
{
    sg_buffer_desc desc = {};
    desc.size = size;
    desc.usage = SG_USAGE_STREAM;
    desc.label = "ui-text-buf";
    return sg_make_buffer(desc);
}

static UiTextBatch make_text_batch()
{
    UiTextBatch result = {};

    result.shader = sg_make_shader(text_prog_shader_desc(sg_query_backend()));

    sg_pipeline_desc desc = {};
    desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2; // position
    desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT2; // uv
    desc.layout.attrs[2].format = SG_VERTEXFORMAT_FLOAT4; // color
    desc.colors[0].blend.enabled = true;
    desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
    desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    desc.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
    desc.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ZERO;
    desc.shader = result.shader;
    desc.index_type = SG_INDEXTYPE_UINT16;
    desc.cull_mode = SG_CULLMODE_NONE;
    desc.depth.write_enabled = true;
    desc.depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    desc.depth.compare = SG_COMPAREFUNC_ALWAYS;
    desc.label = "ui-text-pipeline";
    result.pipeline = sg_make_pipeline(desc);

    // Every quad uses the same pattern of indices.
    Stack<uint16_t> indices = {};
    for (int i = 0; i < TEXT_BATCH_MAX_QUADS; i++)
    {
        for (int corner : {0, 1, 2, 0, 2, 3})
        {
            indices.push(i * 4 + corner);
        }
    }
    sg_buffer_desc index_desc = {};
    index_desc.type = SG_BUFFERTYPE_INDEXBUFFER;
    index_desc.data = {indices.values, indices.count * sizeof(uint16_t)};
    index_desc.label = "ui-text-buf-i";
    result.index_buffer = sg_make_buffer(index_desc);
    indices.deinit();

    result.buffer_size = TEXT_BATCH_MAX_QUADS * 4 * sizeof(UiTextVertex);
    result.vertex_buffer = make_text_vertex_buffer(result.buffer_size);

    return result;
}

UiRenderingCore UiRenderingCore::init()
{
    UiRenderingCore result = {};

    result.buffer = generate_buffer(rendering_2d_generate_square({4, 0}));

    result.shader = sg_make_shader(ui_prog_shader_desc(sg_query_backend()));

    sg_pipeline_desc pipeline_desc = {};
    pipeline_desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2; // position
    pipeline_desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT2; // uv
    pipeline_desc.colors[0].blend.enabled = true;
    pipeline_desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
    pipeline_desc.colors[0].blend.dst_factor_rgb =
        SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    pipeline_desc.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
    pipeline_desc.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ZERO;
    pipeline_desc.shader = result.shader;
    pipeline_desc.index_type = SG_INDEXTYPE_UINT16;
    pipeline_desc.cull_mode = SG_CULLMODE_NONE;
    pipeline_desc.depth.write_enabled = true;
    pipeline_desc.depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    pipeline_desc.depth.compare = SG_COMPAREFUNC_ALWAYS;
    pipeline_desc.label = "ui-pipeline";

    result.pipeline = sg_make_pipeline(pipeline_desc);

    result.bindings.vertex_buffers[0] = result.buffer.vertex_buffer;
    result.bindings.index_buffer = result.buffer.index_buffer;

    result.pass_action.colors[0].load_action = SG_LOADACTION_LOAD;
    result.pass_action.colors[0].store_action = SG_STOREACTION_STORE;

    result.text = make_text_batch();

    result.white_image = result.alloc_image(generate_white_image());
    result.test_image = result.alloc_image(generate_test_image());

    return result;
}

void UiRenderingCore::deinit()
{
    sg_destroy_buffer(this->buffer.vertex_buffer);
    sg_destroy_buffer(this->buffer.index_buffer);

    this->text.vertices.deinit();
    sg_destroy_buffer(this->text.vertex_buffer);
    sg_destroy_buffer(this->text.index_buffer);
    sg_destroy_pipeline(this->text.pipeline);
    sg_destroy_shader(this->text.shader);

    sg_destroy_pipeline(this->pipeline);
    sg_destroy_shader(this->shader);

    for (auto [id, _] : iter(this->images))
    {
        this->dealloc_image(id);
    }

    this->images.deinit();
}

void UiRenderingCore::begin_pipeline()
{
    this->pip_size = {sapp_widthf(), sapp_heightf()};

    filter.color_bottom = 0xFFFFFFFF;
    filter.color_top = 0xFFFFFFFF;

    sg_pass pass = {0};
    pass.action = this->pass_action;
    pass.swapchain = sglue_swapchain();
    sg_begin_pass(&pass);

    sg_apply_pipeline(this->pipeline);
}

void UiRenderingCore::end_pipeline()
{
    flush_text();
    sg_end_pass();
}

UiImageId UiRenderingCore::alloc_image(UiImage image)
{
    return this->images.allocate(image);
}

void UiRenderingCore::dealloc_image(UiImageId id)
{
    UiImage *img = this->images.get(id);
    assert(img && "Trying to deallocate an invalid image id");
    sg_destroy_image(img->image);
    sg_destroy_sampler(img->sampler);
    this->images.remove(id);
}

UiImage *UiRenderingCore::get_image(UiImageId id)
{
    return this->images.get(id);
}

void UiRenderingCore::push_text_quad(UiImageId image,
                                     const UiTextVertex (&corners)[4])
{
    if (image != this->text.image ||
        this->text.vertices.count == TEXT_BATCH_MAX_QUADS * 4)
    {
        flush_text();
        this->text.image = image;
    }

    for (const UiTextVertex &corner : corners)
    {
        this->text.vertices.push(corner);
    }
}

void UiRenderingCore::flush_text()
{
    UiTextBatch &batch = this->text;
    if (batch.vertices.count == 0)
    {
        return;
    }

    UiImage *img = this->get_image(batch.image);
    assert(img && "Trying to render text with an invalid image id");

    sg_range data = {batch.vertices.values,
                     batch.vertices.count * sizeof(UiTextVertex)};
    if (sg_query_buffer_will_overflow(batch.vertex_buffer, data.size))
    {
        // The buffer holds all text of a frame. The old one stays alive until
        // the GPU is done with it.
        sg_destroy_buffer(batch.vertex_buffer);
        batch.buffer_size *= 2;
        batch.vertex_buffer = make_text_vertex_buffer(batch.buffer_size);
    }

    sg_bindings bindings = {};
    bindings.vertex_buffers[0] = batch.vertex_buffer;
    bindings.vertex_buffer_offsets[0] =
        sg_append_buffer(batch.vertex_buffer, &data);
    bindings.index_buffer = batch.index_buffer;
    bindings.fs.images[0] = img->image;
    bindings.fs.samplers[0] = img->sampler;

    sg_apply_pipeline(batch.pipeline);
    sg_apply_bindings(bindings);
    sg_draw(0, batch.vertices.count / 4 * 6, 1);
    sg_apply_pipeline(this->pipeline);

    batch.vertices.count = 0;
}

void UiRenderingCore::render_object(UiBrush brush)
{
    // Most elements that only do layout have no color. Some cover the whole
    // screen, where drawing nothing would keep the GPU busy.
    bool top_visible = brush.color_top.a > 0 && filter.color_top.a > 0;
    bool bottom_visible = brush.color_bottom.a > 0 && filter.color_bottom.a > 0;
    if (!top_visible && !bottom_visible)
    {
        return;
    }

    flush_text();

    if (brush.image == NULL_ID)
    {
        brush.image = this->white_image;
    }

    UiImage *img = this->get_image(brush.image);
    assert(img && "Trying to render with an invalid image id");

    this->bindings.fs.images[0] = img->image;
    this->bindings.fs.samplers[0] = img->sampler;

    sg_apply_bindings(this->bindings);

    ui_vs_params_t vs_params;

    vs_params.radius = brush.radius;
    vs_params.gaps_x = brush.gaps_x;
    vs_params.gaps_y = brush.gaps_y;
    vs_params.fliph = img->fliph ? 1.0 : 0.0;

    vs_params.mvp = matrix;
    vs_params.color_bottom = brush.color_bottom.to_vector4();
    vs_params.color_top = brush.color_top.to_vector4();
    vs_params.filter_color_bottom = filter.color_bottom.to_vector4();
    vs_params.filter_color_top = filter.color_top.to_vector4();
    rect_to_uv(brush.image_region_rect, vector2i_to_vector2(img->size),
               &vs_params.uv_min, &vs_params.uv_max);

    sg_range params_range = SG_RANGE(vs_params);

    sg_apply_uniforms(SG_SHADERSTAGE_VS, SLOT_ui_vs_params, &params_range);
    sg_draw(0, this->buffer.indices, 1);
}

void UiRenderingCore::begin_scissor(Rect r)
{
    flush_text();
    sg_apply_scissor_rectf(r.pos.x, r.pos.y, r.siz.x, r.siz.y, true);
}

void UiRenderingCore::end_scissor()
{
    flush_text();
    sg_apply_scissor_rectf(0, 0, pip_size.x, pip_size.y, true);
}

UiImage ui_image_make_from_data(Buffer data, Vector2i size)
{
    sg_image_desc image_desc = {};
    image_desc.width = size.x;
    image_desc.height = size.y;
    image_desc.pixel_format = SG_PIXELFORMAT_RGBA8;
    image_desc.label = "ui-image";
    image_desc.data.subimage[0][0].ptr = data.data;
    image_desc.data.subimage[0][0].size = data.size;
    sg_sampler_desc sampler_desc = {};
    sampler_desc.min_filter = SG_FILTER_LINEAR;
    sampler_desc.mag_filter = SG_FILTER_LINEAR;
    sampler_desc.wrap_u = SG_WRAP_CLAMP_TO_EDGE;
    sampler_desc.wrap_v = SG_WRAP_CLAMP_TO_EDGE;
    sampler_desc.label = "ui-sampler";

    return {sg_make_image(image_desc), sg_make_sampler(sampler_desc), size};
}
