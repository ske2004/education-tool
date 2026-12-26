#include "growth.hpp"
#include <math.h>

// These have to match garden_soil and sunflower_stem in scripts/models/build.py.
#define SOIL_Y 0.25f
#define STEM_HEIGHT 1.1f

static float between(float value, float low, float high)
{
    return fminf(fmaxf((value - low) / (high - low), 0), 1);
}

static Color mix(unsigned from, unsigned to, float amount)
{
    unsigned result = 0xFF;
    for (int shift = 8; shift < 32; shift += 8)
    {
        float a = (float)(from >> shift & 0xFF);
        float b = (float)(to >> shift & 0xFF);
        result |= (unsigned)(a + (b - a) * amount) << shift;
    }
    return Color::hex(result);
}

static void push_plant(GeneratedObject &object, const PlantGrowth &growth,
                       Vector3 position)
{
    if (!growth.sprouted())
    {
        object.push_model("seed_mound", position);
        return;
    }

    // From 0 for a seedling to 1 for a grown plant
    float age = between(growth.grown, PlantGrowth::SPROUTED, 1);
    if (age < 0.2f)
    {
        object.push_model("seedling", position, Color::hex(0xFFFFFFFF),
                          0.5f + age * 2.5f);
        return;
    }

    float size = 0.35f + 0.65f * between(age, 0.2f, 0.85f);
    switch (growth.crop)
    {
    case Crop::carrots:
        object.push_model("carrot_plant", position, Color::hex(0xFFFFFFFF),
                          size);
        break;
    case Crop::tomatoes:
        object.push_model("tomato_plant", position, Color::hex(0xFFFFFFFF),
                          size);
        // Flowers turn into green tomatoes, and those get red.
        if (age >= 0.75f)
        {
            object.push_model("tomato_fruits", position,
                              mix(0x6FBF4BFF, 0xD0392FFF,
                                  between(age, 0.85f, 1)),
                              size);
        }
        else if (age >= 0.5f)
        {
            object.push_model("tomato_flowers", position,
                              Color::hex(0xFFFFFFFF), size);
        }
        break;
    case Crop::sunflowers:
        object.push_model("sunflower_stem", position, Color::hex(0xFFFFFFFF),
                          size);
        if (age >= 0.5f)
        {
            object.push_model("sunflower_head",
                              position + Vector3{0, STEM_HEIGHT * size, 0},
                              Color::hex(0xFFFFFFFF),
                              0.3f + 0.7f * between(age, 0.5f, 1));
        }
        break;
    case Crop::none:
        break;
    }
}

GeneratedObject genmesh_generate_growth(const PlantGrowth &growth)
{
    GeneratedObject object = {};
    if (growth.water > 0)
    {
        object.push_colored_box(
            {{-0.79f, 0.2f, -0.34f}, {0.79f, SOIL_Y + 0.01f, 0.34f}},
            mix(0x4A3222FF, 0x24160EFF, between(growth.water, 0, 0.5f)));
    }
    if (growth.crop == Crop::none)
    {
        return object;
    }

    bool small = growth.crop == Crop::carrots;
    int columns = small ? 6 : 4;
    int rows = small ? 2 : 1;
    float spacing = small ? 0.26f : 0.4f;
    for (int i = 0; i < rows * columns; i++)
    {
        push_plant(object, growth,
                   {(i % columns - (columns - 1) / 2.0f) * spacing, SOIL_Y,
                    (i / columns - (rows - 1) / 2.0f) * 0.34f});
    }
    return object;
}
