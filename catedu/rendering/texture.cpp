#include "texture.hpp"
#include "catedu/core/memory/buffer.hpp"
#include "lib/stb/stb_image.h"
#include <assert.h>
#include <stdio.h>
#include <vector>

#ifdef _WIN32
#include <io.h>
#define F_OK 0
#define access _access
#else
#include <unistd.h>
#endif

void init_sampler_tex(sg_sampler &s, sg_image &i, Vector2 size, Buffer data,
                      bool mipmaps)
{
    sg_image_desc idesc = {};
    idesc.width = size.x;
    idesc.height = size.y;
    idesc.pixel_format = SG_PIXELFORMAT_RGBA8;
    idesc.label = "educat-generic-image";
    idesc.data.subimage[0][0].ptr = data.data;
    idesc.data.subimage[0][0].size = data.size;
    std::vector<std::vector<unsigned char>> levels;
    int width = idesc.width, height = idesc.height;
    while (mipmaps && (width > 1 || height > 1) &&
           (int)levels.size() + 1 < SG_MAX_MIPMAPS)
    {
        const unsigned char *from = levels.empty()
                                        ? (const unsigned char *)data.data
                                        : levels.back().data();
        int w = width > 1 ? width / 2 : 1, h = height > 1 ? height / 2 : 1;
        std::vector<unsigned char> level(w * h * 4);
        for (int i = 0; i < w * h * 4; i++)
        {
            int x = i / 4 % w * 2, y = i / 4 / w * 2, channel = i % 4;
            int x1 = x + 1 < width ? x + 1 : width - 1;
            int y1 = y + 1 < height ? y + 1 : height - 1;
            x = x < width ? x : width - 1;
            y = y < height ? y : height - 1;
            auto at = [&](int px, int py) {
                return from[(py * width + px) * 4 + channel];
            };
            level[i] = (at(x, y) + at(x1, y) + at(x, y1) + at(x1, y1) + 2) / 4;
        }
        levels.push_back(std::move(level));
        width = w;
        height = h;
    }
    for (size_t i = 0; i < levels.size(); i++)
    {
        idesc.data.subimage[0][i + 1] = {levels[i].data(), levels[i].size()};
    }
    idesc.num_mipmaps = (int)levels.size() + 1;
    sg_sampler_desc sdesc = {};
    if (!levels.empty())
    {
        sdesc.mipmap_filter = SG_FILTER_LINEAR;
        sdesc.max_anisotropy = 4;
    }
    sdesc.min_filter = SG_FILTER_LINEAR;
    sdesc.mag_filter = SG_FILTER_LINEAR;
    sdesc.wrap_u = SG_WRAP_REPEAT;
    sdesc.wrap_v = SG_WRAP_REPEAT;
    sdesc.label = "educat-generic-sampler";

    i = sg_make_image(idesc);
    s = sg_make_sampler(sdesc);
}

Texture Texture::init(const char *png_path, bool mipmaps)
{
    assert(png_path && "Texture::init: png_path is null");
    if (access(png_path, F_OK) != 0)
    {
        fprintf(stderr, "Texture::init: file %s does not exist\n", png_path);
    }
    Texture result = {};
    int width, height, channels;
    stbi_uc *data = stbi_load(png_path, &width, &height, &channels, 4);
    if (!data) {
        fprintf(stderr, "Texture::init: stbi_load failed for '%s'\n", png_path);
        return result;
    }
    Buffer data_buf = {data, size_t(width * height * 4)};
    Vector2 data_dims = {(float)width, (float)height};
    result.size = data_dims;
    for (size_t i = 3; i < data_buf.size; i += 4)
    {
        if (data[i] < 255)
        {
            result.transparent = true;
            break;
        }
    }

    init_sampler_tex(result.sysid_sampler, result.sysid_texture, data_dims,
                     data_buf, mipmaps);

    stbi_image_free(data);

    return result;
}

void Texture::deinit()
{
    sg_destroy_sampler(this->sysid_sampler);
    sg_destroy_image(this->sysid_texture);
}

Texture Texture::uncropped()
{
    Texture tex = *this;
    tex.crop = {};
    tex.if_crop = false;
    return tex;
}

Texture Texture::cropped(Rect crop)
{
    Texture tex = *this;
    tex.crop = crop;
    tex.if_crop = true;
    return tex;
}

Vector2 Texture::uv_min()
{
    return {crop.pos.x / size.x, crop.pos.y / size.y};
}

Vector2 Texture::uv_max()
{
    return {(crop.pos.x + crop.siz.x) / size.x,
            (crop.pos.y + crop.siz.y) / size.y};
}

bool Texture::if_valid()
{
    return this->sysid_texture.id != SG_INVALID_ID &&
           this->sysid_sampler.id != SG_INVALID_ID;
}
