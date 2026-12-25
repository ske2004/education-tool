///
/// BRIEF: Rendering core for UI
///

#pragma once
#include "catedu/core/math/math.hpp"
#include "catedu/core/memory/buffer.hpp"
#include "catedu/core/storage/stack.hpp"
#include "catedu/core/storage/table.hpp"
#include "catedu/rendering/color.hpp"
#include "sokol/sokol_gfx.h"

struct UiFilter
{
    Color color_top;
    Color color_bottom;
};

struct UiBuffer
{
    sg_buffer vertex_buffer;
    sg_buffer index_buffer;
    size_t indices;
};

typedef TableId UiImageId;

struct UiImage
{
    sg_image image;
    sg_sampler sampler;
    Vector2i size;
    bool fliph;
};

struct UiBrush
{
    Color color_bottom;
    Color color_top;
    UiImageId image;
    Rect image_region_rect;
    Vector4 radius;
    Vector4 gaps_x;
    Vector4 gaps_y;
};

struct UiTextVertex
{
    Vector2 position; // In clip space
    Vector2 uv;
    Vector4 color;
};

// Glyphs waiting to be drawn together. They share one image.
struct UiTextBatch
{
    sg_shader shader;
    sg_pipeline pipeline;
    sg_buffer vertex_buffer;
    sg_buffer index_buffer;
    size_t buffer_size;
    UiImageId image;
    Stack<UiTextVertex> vertices;
};

struct UiRenderingCore
{
    UiBuffer buffer;
    sg_pass_action pass_action;
    sg_bindings bindings;
    sg_pipeline pipeline;
    sg_shader shader;
    UiImageId white_image;
    UiImageId test_image;
    Table<UiImage> images;
    Matrix4 matrix;
    Rect rect;
    UiFilter filter;
    UiTextBatch text;

    // Per pipeline
    Vector2 pip_size;

    static UiRenderingCore init();
    void deinit();
    void begin_pipeline();
    void end_pipeline();

    UiImageId alloc_image(UiImage image);
    void dealloc_image(UiImageId id);
    UiImage *get_image(UiImageId id);

    void render_object(UiBrush brush);
    // Adds a glyph to the text batch. The corners go around the quad.
    void push_text_quad(UiImageId image, const UiTextVertex (&corners)[4]);
    // Draws the text batch. Everything that draws or changes how things are
    // drawn has to call this first, to keep the drawing order.
    void flush_text();
    void begin_scissor(Rect rect);
    void end_scissor();
};

UiImage ui_image_make_from_data(Buffer data, Vector2i size);
