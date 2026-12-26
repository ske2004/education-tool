#pragma once
#include "sokol/sokol_gfx.h"

// Copies an RGBA8 render target into `pixels`, from the top row down. It has to
// be called between frames, and gives what the last committed frame rendered.
// Only exists on macOS, in impl.m.
extern "C" void metal_read_pixels(sg_image image, int width, int height,
                                  void *pixels);
