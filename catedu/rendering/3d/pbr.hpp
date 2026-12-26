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
#include "catedu/rendering/surface.hpp"
#include "model.hpp"

// How many samples smooth the edges, in every pass of the renderer
#define RENDER_SAMPLES 4

struct Params
{
    Vector4 color_mul;
    Matrix4 model;
    Matrix4 viewproj;
    Vector4 light_color;
    Vector4 ambient_color;
    Vector3 light_dir;
    float lightness;
    // Replaces the surfaces of the model when it isn't plain.
    Surface surface;
};

// One copy of a model
struct ModelInstance
{
    Matrix4 model;
    Vector4 color;
    float surface;
};

// Copies of a model that are drawn with one call
struct ModelBatch
{
    Model model;
    // The instances share everything here but `model` and `color_mul`.
    Params params;
    Stack<ModelInstance> instances;
    // Where they are in the instance buffer
    int offset;
};

struct ModelQueue
{
    // Batches past `used` are left from earlier passes, to reuse their memory.
    Stack<ModelBatch> batches;
    size_t used;
};

// The light of a place. A pass starts without shadows and textures, which is how
// small pictures of things look best.
struct Atmosphere
{
    // The direction of the light that casts shadows
    Vector3 light_dir;
    // From 0 to 1
    float shadows;
    Vector4 sky_color;
    bool detail;
};

struct Renderer
{
    sg_shader shader;
    // Without blending, the GPU skips what is hidden behind solid things.
    sg_pipeline solid_pipeline;
    sg_pipeline transparent_pipeline;
    sg_pass_action pass_action;
    Camera camera;
    // Set it between the beginning and the end of a pass.
    Atmosphere atmosphere;
    // Moves the water.
    float seconds;

    sg_shader shadow_shader;
    sg_pipeline shadow_pipeline;
    sg_image shadow_map;
    sg_sampler shadow_sampler;
    sg_attachments shadow_attachments;
    // Random values, for the textures of surfaces
    sg_image noise_map;
    sg_sampler noise_sampler;

    // What `end_pass` draws
    sg_pass pass;
    bool to_screen;
    // Whether the scene of this frame still has to go on the screen
    bool scene_ready;

    // The scene for the screen is drawn here and then copied, so that only it
    // has many samples and not everything that comes on top.
    sg_image scene_samples, scene, scene_depth;
    sg_attachments scene_attachments;
    int scene_width, scene_height;
    sg_shader copy_shader;
    sg_pipeline copy_pipeline;
    sg_sampler copy_sampler;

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
    // Puts what was drawn since `begin_pass` on the screen. Has to be called
    // in the screen pass, see `screen_pass.hpp`.
    void copy_to_screen();

    void start(sg_pass pass);
    void resize_scene(int width, int height);
    void upload_instances();
    void draw_shadows(Matrix4 light);
    void draw_queue(ModelQueue &queue, const struct ShadowView &shadow);
};
