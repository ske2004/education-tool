#include "plant_growth.hpp"
#include <math.h>

// In hours of the game's day
#define SPROUTING_HOURS 2.0f
#define GROWING_HOURS 6.0f
#define WATER_HOURS 3.0f

bool is_daylight(float time_of_day)
{
    return time_of_day >= 6 && time_of_day < 18;
}

void PlantGrowth::plant(Crop new_crop)
{
    if (crop == Crop::none)
    {
        crop = new_crop;
        grown = 0;
    }
}

void PlantGrowth::pour_water()
{
    water = 1;
}

void PlantGrowth::clear()
{
    *this = {};
}

bool PlantGrowth::sprouted() const
{
    return grown >= SPROUTED;
}

bool PlantGrowth::ripe() const
{
    return crop != Crop::none && grown >= 1;
}

bool PlantGrowth::growing(float time_of_day) const
{
    return crop != Crop::none && !ripe() && water > 0 &&
           (!sprouted() || is_daylight(time_of_day));
}

void PlantGrowth::advance(float hours, float time_of_day)
{
    if (growing(time_of_day))
    {
        float speed = sprouted() ? (1 - SPROUTED) / GROWING_HOURS
                                 : SPROUTED / SPROUTING_HOURS;
        grown = fminf(grown + hours * speed, 1);
    }
    water = fmaxf(water - hours / WATER_HOURS, 0);
}
