#pragma once
#include <stdint.h>

// What something is made of, which gives it a texture. The shader draws the
// textures, see `pbr.glsl`, and `scripts/models/build.py` uses the same numbers
// for the colors of models.
enum class Surface : uint8_t
{
    plain,
    grass,
    asphalt,
    water,
    plaster,
    masonry,
    brick,
    roof,
    wood,
    leaves,
    metal,
    glass,
    rock,
    // Grass that sways in the wind
    blades,
};
