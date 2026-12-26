#include "benchmark.hpp"
#include "catedu/scene/sample_world.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>

#if defined(__APPLE__)
#include "catedu/sys/metal_timing.hpp"
#endif

// The camera moves to the player first, and caches fill up.
#define WARMUP_FRAMES 90
#define MEASURED_FRAMES 180

struct BenchmarkSpot
{
    const char *name;
    // The building to go into, or null to stand outside at `x` and `y`
    const char *building;
    float x, y;
};

static const BenchmarkSpot SPOTS[] = {
    {"Crossroads", nullptr, 0, -2},   {"By the library", nullptr, 0, 11},
    {"By the monastery", nullptr, 22, 9}, {"Garden", nullptr, 30, 15},
    {"In the school", "castle_school", 0, 0}, {"In the cathedral", "cathedral", 0, 0},
};
static const size_t SPOT_COUNT = sizeof(SPOTS) / sizeof(SPOTS[0]);

// How long this thread has been working, in milliseconds. It leaves out the time
// it waits for the screen, except on Windows.
static double busy_time()
{
#if defined(_WIN32)
    std::chrono::duration<double, std::milli> now =
        std::chrono::steady_clock::now().time_since_epoch();
    return now.count();
#else
    timespec now = {};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now);
    return now.tv_sec * 1000.0 + now.tv_nsec / 1000000.0;
#endif
}

static double average(const std::vector<double> &values)
{
    double sum = 0;
    for (double value : values)
    {
        sum += value;
    }
    return values.empty() ? 0 : sum / values.size();
}

// The time that 99 of 100 frames stay under
static double slowest(std::vector<double> values)
{
    if (values.empty())
    {
        return 0;
    }
    std::sort(values.begin(), values.end());
    return values[(values.size() - 1) * 99 / 100];
}

void Benchmark::init()
{
    entry.show_debug = false;
    entry.init();
    entry.mode = RuntimeMode::editor;
    entry.editor = GuiEditor::init(&entry.ui_state);
    town = generate_sample_world();

    printf("%d x %d pixels, times in milliseconds\n", sapp_width(),
           sapp_height());
    printf("%-18s %8s %8s %8s %8s %8s\n", "", "CPU", "CPU 99%", "GPU",
           "GPU 99%", "shown/s");
    while (spot < SPOT_COUNT && !go_to_spot())
    {
        spot++;
    }
}

bool Benchmark::go_to_spot()
{
    const BenchmarkSpot &target = SPOTS[spot];
    World world = town.world.clone();
    if (target.building)
    {
        Place *inside = nullptr;
        for (auto &object : iter(world.first->objects))
        {
            if (object.place && strcmp(object.id, target.building) == 0)
            {
                inside = object.place;
            }
        }
        if (!inside)
        {
            world.destroy();
            return false;
        }
        world.first = world.current = inside;
    }
    else
    {
        world.current = world.first;
        for (auto &object : iter(world.first->objects))
        {
            if (object.type == Object::Type::player)
            {
                object.x = target.x;
                object.y = target.y;
            }
        }
    }

    GuiEditor &editor = entry.editor;
    if (editor.playtesting)
    {
        editor.playtest.destroy();
    }
    editor.playtest = Playtest::create(world);
    // Without the story, which would stop everybody
    editor.playtest.current = nullptr;
    editor.playtesting = true;

    frame_number = 0;
    cpu.clear();
    intervals.clear();
    std::lock_guard<std::mutex> lock(gpu_mutex);
    gpu.clear();
    measuring = false;
    return true;
}

void Benchmark::gpu_done(double seconds, void *user)
{
    Benchmark *self = (Benchmark *)user;
    std::lock_guard<std::mutex> lock(self->gpu_mutex);
    if (self->measuring)
    {
        self->gpu.push_back(seconds * 1000);
    }
}

void Benchmark::report()
{
    std::lock_guard<std::mutex> lock(gpu_mutex);
    printf("%-18s %8.2f %8.2f ", SPOTS[spot].name, average(cpu), slowest(cpu));
    if (gpu.empty())
    {
        printf("%8s %8s ", "-", "-"); // Only known on macOS
    }
    else
    {
        printf("%8.2f %8.2f ", average(gpu), slowest(gpu));
    }
    printf("%8.1f\n", 1000 / average(intervals));
    fflush(stdout);
}

void Benchmark::frame()
{
    if (spot < SPOT_COUNT && frame_number == WARMUP_FRAMES + MEASURED_FRAMES)
    {
        report();
        do
        {
            spot++;
        } while (spot < SPOT_COUNT && !go_to_spot());
    }
    if (spot >= SPOT_COUNT && frame_number > WARMUP_FRAMES + MEASURED_FRAMES + 10)
    {
        // The GPU is done with the last frame that calls `gpu_done`.
        sapp_quit();
    }

    // The same time of the day everywhere
    entry.editor.playtest.world.time_of_day = 12;

    Clock::time_point start = Clock::now();
    double busy_start = busy_time();
    entry.frame();
    double busy = busy_time() - busy_start;
    std::chrono::duration<double, std::milli> since_last = start - last_start;
    last_start = start;

    if (frame_number >= WARMUP_FRAMES)
    {
        cpu.push_back(busy);
        intervals.push_back(since_last.count());
        std::lock_guard<std::mutex> lock(gpu_mutex);
        measuring = true;
    }
    frame_number++;
#if defined(__APPLE__)
    if (spot < SPOT_COUNT)
    {
        metal_time_frame(gpu_done, this);
    }
#endif
}

void Benchmark::cleanup()
{
    if (entry.editor.playtesting)
    {
        entry.editor.playtest.destroy();
        entry.editor.playtesting = false;
    }
    town.destroy();
    entry.cleanup();
}

// Nothing the user does changes the results.
void Benchmark::input(const sapp_event *event)
{
    (void)event;
}
