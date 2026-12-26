#pragma once

// The pass that draws on the screen. A frame has only one, which the scene, the
// user interface and the debug windows share: the Metal backend presents the
// picture at the end of each pass on the screen, and macOS can crash when a
// picture is presented more than once.
void begin_screen_pass();
void end_screen_pass();
