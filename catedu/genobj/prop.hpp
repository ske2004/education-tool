#pragma once
#include "generator.hpp"
#include <stddef.h>

// A prop and the model it's drawn with, both under the same name.
struct PropModel
{
    const char *id;
    // Lifts the model so it rests on the ground.
    float y_offset;
    // The model of the part that shines at night, or null.
    const char *glow_id;
    // The model of the ball that turns on a globe, or null.
    const char *ball_id;
    // The area on the ground that people can't walk through, relative to the
    // prop. Empty for props that lie flat.
    Rect footprint;
    // The model of the part that a lesson or a puzzle replaces, or null. It's
    // what's drawn on a blackboard, for example.
    const char *idle_id;
};

extern const PropModel PROP_MODELS[];
extern const size_t PROP_MODEL_COUNT;

// Every prop ID the editor offers.
extern const char *const PROP_IDS[];
extern const size_t PROP_ID_COUNT;

const PropModel *find_prop_model(const char *id);
// The plain box drawn for a prop without an ID.
GeneratedObject genmesh_generate_prop();
