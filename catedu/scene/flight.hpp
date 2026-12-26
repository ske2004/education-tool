#pragma once
#include "world.hpp"

// The highest and the lowest that a broom goes
#define FLIGHT_CEILING 18.0f
#define FLIGHT_FLOOR 0.5f
// How far from the middle of the world it goes, along each axis
#define FLIGHT_REACH 60.0f

// The ID of a star to catch in the air
#define STAR_ID "sky_star"

// How high the top of an object is, at a point relative to its middle. It's 0
// for what people walk on or through.
float object_height(const Object &object, Vector2 at);

// The top of whatever is under somebody at this place, or 0 for the ground.
float height_under(Place &place, Vector2 position);

// What a star tells, by what it floats over
const char *star_fact(Place &place, const Object &star);
