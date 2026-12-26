#include "screen_pass.hpp"
#include "sokol/sokol_app.h"
#include "sokol/sokol_gfx.h"
#include <assert.h>
#include <sokol/sokol_glue.h>

void begin_screen_pass()
{
    static uint64_t last_frame = UINT64_MAX;
    assert(last_frame != sapp_frame_count() &&
           "A frame can only have one pass on the screen");
    last_frame = sapp_frame_count();

    sg_pass pass = {};
    pass.action.colors[0].load_action = SG_LOADACTION_CLEAR;
    pass.action.colors[0].store_action = SG_STOREACTION_STORE;
    pass.action.colors[0].clear_value = {0.1f, 0.1f, 0.12f, 1};
    pass.swapchain = sglue_swapchain();
    sg_begin_pass(&pass);
}

void end_screen_pass()
{
    sg_end_pass();
}
