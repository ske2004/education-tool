#pragma once
#include "catedu/core/math/math.hpp"
#include "sokol/sokol_gfx.h"

struct Texture
{
    sg_image sysid_texture;
    sg_sampler sysid_sampler;
    Vector2 size;
    // Whether any pixel lets the things behind it show
    bool transparent;

    bool if_crop;
    Rect crop;

    // Mipmaps are smaller copies, which keep it calm where it's far away.
    static Texture init(const char *png_path, bool mipmaps = false);
    void deinit();

    Texture uncropped();
    Texture cropped(Rect crop);

    Vector2 uv_min();
    Vector2 uv_max();

    bool if_valid();
};
