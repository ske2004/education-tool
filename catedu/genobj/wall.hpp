#pragma once
#include "generator.hpp"

enum class WallLook
{
    outdoor,
    // Plaster and wood panels
    indoor,
    // Cut off near the floor, so that the camera sees over it
    indoor_low,
};

GeneratedObject genmesh_generate_wall(WallLook look = WallLook::outdoor);
