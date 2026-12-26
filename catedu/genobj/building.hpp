#pragma once
#include "generator.hpp"

struct BuildingLook
{
    Color wall, trim, roof, door;
    // The model of the sign over the door, or null.
    const char *sign;
    // A pointed roof with tiles, or else a flat one
    bool gable;
    bool flower_boxes;
};

// The IDs that give a building a look of its own.
extern const char *const BUILDING_IDS[];
extern const size_t BUILDING_ID_COUNT;

// Buildings without a known ID get a look by chance from `seed`.
BuildingLook find_building_look(const char *id, unsigned seed,
                                int floor_count);

// How high a building is at a point relative to its middle, or 0 outside of it.
float building_height(int floor_count, const char *id, unsigned seed,
                      Vector2 at);

GeneratedObject genmesh_generate_building(int floor_count, const char *id = "",
                                          unsigned seed = 0);
