///
/// @file pbr.hpp
/// @brief Declarations for the PBR (Physically Based Rendering) module.
///

#pragma once

// The include order matters here.
// clang-format off
#include "sokol/sokol_gfx.h"
#include "catedu/core/math/math.hpp"
// clang-format on

#include "catedu/core/storage/stack.hpp"
#include "catedu/rendering/3d/camera.hpp"
#include "model.hpp"

struct Params
{
    Vector4 color_mul;
    Matrix4 model;
    Matrix4 viewproj;
    Vector4 light_color;
    Vector4 ambient_color;
    Vector3 light_dir;
    float lightness;
};

// One copy of a model
struct ModelInstance
{
    Matrix4 model;
    Vector4 color;
};

// Copies of a model that are drawn with one call
struct ModelBatch
{
    Model model;
    // The instances share everything here but `model` and `color_mul`.
    Params params;
    Stack<ModelInstance> instances;
};

struct ModelQueue
{
    // Batches past `used` are left from earlier passes, to reuse their memory.
    Stack<ModelBatch> batches;
    size_t used;
};

struct Renderer
{
    sg_shader shader;
    sg_pipeline pipeline;
    sg_pipeline offscreen_pipeline;
    sg_pass_action pass_action;
    Camera camera;

    ModelQueue solid;
    ModelQueue transparent;
    sg_buffer instance_buffer;
    size_t instance_buffer_size;

    static Renderer init();
    void deinit();

    void begin_pass();
    void begin_pass_offscreen(sg_pass_action pa, sg_attachments att);
    // Queues a model, the queue is drawn in `end_pass`. Solid models are drawn
    // grouped, and then transparent ones in the order they were queued.
    void render_model(const Model &model, Params params);
    void end_pass();

    void draw_queue(ModelQueue &queue);
};
