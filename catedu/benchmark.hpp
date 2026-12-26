///
/// BRIEF: Measures how long frames of the game take, for `--benchmark`
///

#pragma once
#include "entry.hpp"
#include <chrono>
#include <mutex>
#include <vector>

// Plays the sample town in a window, standing still at a few spots, and prints
// how long the CPU and the GPU work on a frame there. Screens limit how many
// frames are shown, so the times tell more than the frame rate.
struct Benchmark : SokolSetup
{
    void init();
    void frame();
    void cleanup();
    void input(const sapp_event *event);

private:
    using Clock = std::chrono::steady_clock;

    Entry entry;
    Dispatcher town;
    size_t spot = 0;
    int frame_number = 0;
    Clock::time_point last_start;
    // In milliseconds
    std::vector<double> cpu, intervals;

    // The GPU finishes frames on another thread.
    std::mutex gpu_mutex;
    std::vector<double> gpu;
    bool measuring = false;

    // Returns false when the town doesn't have this spot.
    bool go_to_spot();
    void report();
    static void gpu_done(double seconds, void *user);
};
