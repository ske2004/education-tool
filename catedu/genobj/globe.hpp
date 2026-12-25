#pragma once
#include "catedu/core/math/math.hpp"

// The middle of the globe's ball, relative to where the globe stands.
constexpr Vector3 GLOBE_CENTER = {0, 0.72f, 0};

struct Continent
{
    const char *name;
    // Roughly its middle, in degrees.
    float longitude, latitude;
    const char *fact;
};

enum
{
    CONTINENT_COUNT = 7
};
extern const Continent CONTINENTS[CONTINENT_COUNT];

// Where the ball sits when it's turned east by `spin` degrees around its axis,
// which is tilted like the Earth's.
Matrix4 globe_ball_matrix(float spin);

// The direction from the middle of the ball to a place on it, by its longitude
// and latitude in degrees.
Vector3 globe_place_direction(float spin, float longitude, float latitude);

// The spin that turns a longitude towards a viewer, who is in the direction
// `viewer` from the globe. Between 0 and 360.
float globe_spin_facing(float longitude, Vector3 viewer);

// A globe that was given a push, and slows down until it stops at `to`.
struct GlobeSpin
{
    float from, to;
    // In seconds
    float time;

    // Spins at least two full turns to the east.
    static GlobeSpin create(float from, float landing);
    float angle() const;
    bool done() const;
};
