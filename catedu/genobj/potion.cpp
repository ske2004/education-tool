#include "potion.hpp"
#include <math.h>

// These have to match cauldron in scripts/models/build.py.
#define JUICE_Y 0.84f
#define JUICE_RADIUS 0.36f

// Where the glasses float
#define GLASS_Y 0.9f
#define GLASS_Z 0.5f
#define GLASS_GAP 0.24f

static const Color COLORS[POTION_COLORS] = {
    Color::hex(0xF0406EFF), Color::hex(0xC24A9CFF), Color::hex(0x7E4BB5FF),
    Color::hex(0x3F78D0FF), Color::hex(0x2FB598FF)};

Color potion_color(float level)
{
    float at = clamp(level + POTION_REACH, 0.0f, (float)(POTION_COLORS - 1));
    int low = min((int)at, POTION_COLORS - 2);
    Vector4 from = COLORS[low].to_vector4(), to = COLORS[low + 1].to_vector4();
    Vector4 mixed = from + (to - from) * (at - low);
    auto byte = [](float value) { return (uint32_t)roundf(value * 255); };
    return Color::hex(byte(mixed.x) << 24 | byte(mixed.y) << 16 |
                      byte(mixed.z) << 8 | 0xFF);
}

static float ease_between(float from, float to, float value)
{
    float t = clamp((value - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

GeneratedObject genmesh_generate_potion(const PotionPuzzle &puzzle)
{
    GeneratedObject object = {};
    const Color white = Color::hex(0xFFFFFFFF);
    // The spoon falls in first, and then the color changes.
    const float changed = ease_between(0.35f, 1, puzzle.mixing);
    const float level = lerp((float)puzzle.last_level, (float)puzzle.level,
                             puzzle.last_spoon ? changed : 1);
    const Color juice = potion_color(level);
    object.push_model("potion_juice", {0, JUICE_Y, 0}, juice);

    if (puzzle.last_spoon && puzzle.mixing < 0.35f)
    {
        float fall = puzzle.mixing / 0.35f;
        for (int i = 0; i < 5; i++)
        {
            float angle = i * MATH_TAU / 5;
            object.push_model(
                "atom",
                {0.05f * cosf(angle), lerp(1.4f + 0.05f * i, JUICE_Y, fall * fall),
                 0.05f * sinf(angle) - 0.1f},
                Color::hex(puzzle.last_spoon < 0 ? 0xFFE24DFF : 0xF7F7F2FF),
                0.028f);
        }
    }

    // An acid and a base make a gas together, so there's a lot of foam.
    bool foams = puzzle.fizzes() && puzzle.mixing > 0.35f && puzzle.mixing < 1;
    int bubbles = foams ? 22 : 5;
    for (int i = 0; i < bubbles; i++)
    {
        float angle = i * 2.4f;
        float out = JUICE_RADIUS * 0.85f * sqrtf((i + 0.5f) / bubbles);
        float up = foams ? fmodf(puzzle.mixing * 3 + i * 0.37f, 1) : 0;
        float size = foams ? 0.045f * sinf(MATH_PI * (0.1f + 0.9f * up))
                           : 0.022f + 0.006f * (i % 3);
        object.push_model(
            "atom",
            {out * cosf(angle), JUICE_Y + 0.02f + up * 0.16f, out * sinf(angle)},
            foams ? white : juice, size);
    }

    for (int i = 0; i < POTION_COLORS; i++)
    {
        Vector3 at = {(i - POTION_REACH) * GLASS_GAP, GLASS_Y, GLASS_Z};
        object.push_model("potion_glass", at);
        object.push_model("potion_glass_juice", at,
                          potion_color((float)(i - POTION_REACH)));
    }
    if (puzzle.stage == PotionPuzzle::Stage::puzzle && !puzzle.about_mystery())
    {
        object.push_model("potion_star",
                          {puzzle.target * GLASS_GAP, GLASS_Y + 0.36f, GLASS_Z});
    }
    return object;
}
