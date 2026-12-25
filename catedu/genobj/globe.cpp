#include "globe.hpp"

#define AXIS_TILT_DEG 23.4f
#define SPIN_SECONDS 4.0f
#define FULL_TURNS 2

// The model's angle to the longitude 0, from `globe_direction` in
// scripts/models/build.py.
#define MODEL_LONGITUDE_OFFSET 140.0f

const Continent CONTINENTS[CONTINENT_COUNT] = {
    {"Africa", 20, 5,
     "Africa is the only continent crossed by both the equator and the prime "
     "meridian."},
    // The side where it reaches furthest from the pole, with only ocean above.
    {"Antarctica", 90, -80,
     "Antarctica is the coldest continent. Most of the world's fresh water is "
     "frozen in its ice."},
    {"Asia", 90, 40,
     "Asia is the largest continent. More than half of all people live here."},
    {"Australia", 134, -25,
     "Australia is the smallest continent. Kangaroos and koalas live in the "
     "wild here."},
    {"Europe", 18, 50,
     "Europe and Asia are one big piece of land. The Ural Mountains are part "
     "of the border between them."},
    {"North America", -98, 45,
     "Greenland, the largest island in the world, is a part of North America."},
    {"South America", -60, -15,
     "South America has the Amazon, the largest rainforest in the world."},
};

static float wrap_degrees(float angle)
{
    angle = fmodf(angle, 360.0f);
    return angle < 0 ? angle + 360.0f : angle;
}

Matrix4 globe_ball_matrix(float spin)
{
    return Matrix4::translate(GLOBE_CENTER) *
           Matrix4::rotate_z(AXIS_TILT_DEG * MATH_DEG_TO_RAD) *
           Matrix4::rotate_y(spin * MATH_DEG_TO_RAD);
}

Vector3 globe_place_direction(float spin, float longitude, float latitude)
{
    float angle = (longitude + MODEL_LONGITUDE_OFFSET) * MATH_DEG_TO_RAD;
    float height = latitude * MATH_DEG_TO_RAD;
    Vector3 place = {sinf(angle) * cosf(height), sinf(height),
                     -cosf(angle) * cosf(height)};
    return globe_ball_matrix(spin) * place - GLOBE_CENTER;
}

float globe_spin_facing(float longitude, Vector3 viewer)
{
    // Which way the viewer is, as seen from the tilted axis
    Vector3 local =
        Matrix4::rotate_z(-AXIS_TILT_DEG * MATH_DEG_TO_RAD) * viewer;
    float angle = atan2f(local.x, -local.z) * MATH_RAD_TO_DEG;
    return wrap_degrees(angle - longitude - MODEL_LONGITUDE_OFFSET);
}

GlobeSpin GlobeSpin::create(float from, float landing)
{
    return {from,
            from + FULL_TURNS * 360.0f + wrap_degrees(landing - from), 0};
}

float GlobeSpin::angle() const
{
    float left = 1.0f - clamp(time / SPIN_SECONDS, 0.0f, 1.0f);
    return wrap_degrees(to - (to - from) * left * left * left);
}

bool GlobeSpin::done() const
{
    return time >= SPIN_SECONDS;
}
