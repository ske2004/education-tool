#define SOKOL_METAL
#define SOKOL_IMPL

#ifdef RUN_TESTS
#define SOKOL_NO_ENTRY
#endif

#include "sokol/sokol_app.h"
#include "sokol/sokol_gfx.h"
#include "sokol/sokol_log.h"
#include "sokol/sokol_glue.h"

// See catedu/sys/metal_readback.hpp. It's here because it needs sokol's own
// command queue, which runs the copy after the frames committed before it.
void metal_read_pixels(sg_image image, int width, int height, void *pixels)
{
    sg_mtl_image_info info = sg_mtl_query_image_info(image);
    id<MTLTexture> texture = (__bridge id<MTLTexture>)info.tex[info.active_slot];
    NSUInteger row_bytes = (NSUInteger)width * 4;
    NSUInteger size = row_bytes * (NSUInteger)height;

    // The CPU can't read the texture itself, only a shared buffer.
    id<MTLBuffer> buffer =
        [_sg.mtl.device newBufferWithLength:size
                                    options:MTLResourceStorageModeShared];
    id<MTLCommandBuffer> commands = [_sg.mtl.cmd_queue commandBuffer];
    id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
    [blit copyFromTexture:texture
                     sourceSlice:0
                     sourceLevel:0
                    sourceOrigin:MTLOriginMake(0, 0, 0)
                      sourceSize:MTLSizeMake(width, height, 1)
                        toBuffer:buffer
               destinationOffset:0
          destinationBytesPerRow:row_bytes
        destinationBytesPerImage:size];
    [blit endEncoding];
    [commands commit];
    [commands waitUntilCompleted];

    memcpy(pixels, [buffer contents], size);
    _SG_OBJC_RELEASE(buffer);
}

// See catedu/sys/metal_timing.hpp.
void metal_time_frame(void (*done)(double seconds, void *user), void *user)
{
    if (_sg.mtl.cmd_buffer == nil)
    {
        return;
    }
    [_sg.mtl.cmd_buffer addCompletedHandler:^(id<MTLCommandBuffer> buffer) {
      done(buffer.GPUEndTime - buffer.GPUStartTime, user);
    }];
}
