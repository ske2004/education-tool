#pragma once

// Calls `done` with how long the GPU worked on the current frame. It has to be
// called after the frame's last pass, and `done` runs on another thread. Only
// exists on macOS, in impl.m.
extern "C" void metal_time_frame(void (*done)(double seconds, void *user),
                                 void *user);
