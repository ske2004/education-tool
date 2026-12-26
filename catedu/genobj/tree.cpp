#include "tree.hpp"

GeneratedObject genmesh_generate_tree(unsigned look)
{
    static const char *const KINDS[] = {"linden", "birch", "spruce"};
    // The low bits also decide which way it's turned.
    look >>= 4;
    // Up to 1, since colors can't be brighter
    float shade = 0.84f + (look / 3 % 5) * 0.04f;

    GeneratedObject obj = {};
    obj.push_model(KINDS[look % 3], {0, 0, 0},
                   Color(Vector4{shade, shade, shade, 1}));
    return obj;
}

float plant_turn(unsigned look)
{
    return look % 16 * (MATH_TAU / 16);
}
