#pragma once

enum class Crop
{
    none,
    carrots,
    tomatoes,
    sunflowers
};

enum
{
    CROP_COUNT = 4
};

// What grows in a garden bed. Seeds only need water, since they have food of
// their own, and plants with leaves need sunlight too.
struct PlantGrowth
{
    Crop crop;
    // From 0 for a seed to 1 when it can be picked
    float grown;
    // From 0 for dry soil to 1 for freshly watered
    float water;

    // From here on, the plants are above the ground.
    static constexpr float SPROUTED = 0.25f;

    void plant(Crop new_crop);
    void pour_water();
    // Leaves an empty bed.
    void clear();

    bool sprouted() const;
    bool ripe() const;
    // Whether it has everything it needs at this time of the day
    bool growing(float time_of_day) const;
    void advance(float hours, float time_of_day);
};

// Whether there's enough light for leaves to make food
bool is_daylight(float time_of_day);
