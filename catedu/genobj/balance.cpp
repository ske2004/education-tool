#include "balance.hpp"
#include "chalk.hpp"
#include <math.h>

// These have to match scripts/models/build.py.
#define BEAM_Y 1.05f
#define BEAM_STEP 0.088f
#define HOOK_DEPTH 0.05f
#define SHELF_Y 0.565f
#define WEIGHT_HEIGHT 0.155f

static float weight_scale(int mass)
{
    return 0.75f + 0.11f * mass;
}

// `hook` is where the weight hangs from.
static void push_weight(GeneratedObject &object, int mass, Vector3 hook,
                        unsigned color)
{
    float scale = weight_scale(mass);
    object.push_model("balance_weight", hook, Color::hex(color), scale);
    // Its mass is written on the front.
    object.push_model(chalk_model('0' + mass),
                      hook + Vector3{0, -0.112f, -0.05f} * scale,
                      Color::hex(0xFFFFFFFF), 0.4f * scale);
}

GeneratedObject genmesh_generate_balance(const BalancePuzzle &puzzle)
{
    GeneratedObject object = {};
    const Vector3 pivot = {0, BEAM_Y, 0};

    object.push_model("balance_beam", pivot);
    object.tilt_last(pivot, puzzle.angle);
    for (int step = -BALANCE_STEPS; step <= BALANCE_STEPS; step++)
    {
        if (step != 0)
        {
            int distance = step < 0 ? -step : step;
            object.push_model(chalk_model('0' + distance),
                              pivot + Vector3{step * BEAM_STEP, 0.002f, -0.018f},
                              Color::hex(0x26262EFF), 0.32f);
            object.tilt_last(pivot, puzzle.angle);
        }
    }

    // Weights hang straight down no matter how the beam is turned.
    auto hook = [&](int step) {
        float along = step * BEAM_STEP;
        return pivot + Vector3{along * cosf(puzzle.angle) +
                                   HOOK_DEPTH * sinf(puzzle.angle),
                               along * sinf(puzzle.angle) -
                                   HOOK_DEPTH * cosf(puzzle.angle),
                               0};
    };
    for (int i = 0; i < puzzle.left_count; i++)
    {
        push_weight(object, puzzle.left[i].mass, hook(-puzzle.left[i].distance),
                    0x3F7FD0FF);
    }

    int mass = puzzle.right.mass;
    push_weight(object, mass,
                puzzle.right.distance
                    ? hook(puzzle.right.distance)
                    : Vector3{0.22f, SHELF_Y + WEIGHT_HEIGHT * weight_scale(mass),
                              0},
                0xD0503FFF);
    return object;
}
