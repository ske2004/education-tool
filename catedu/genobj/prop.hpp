#pragma once
#include "generator.hpp"
#include <stddef.h>

// A prop and the model it's drawn with, both under the same name.
struct PropModel
{
    const char *id;
    // Lifts the model so it rests on the ground.
    float y_offset;
};

extern const PropModel PROP_MODELS[];
extern const size_t PROP_MODEL_COUNT;

// Every prop ID the editor offers.
extern const char *const PROP_IDS[];
extern const size_t PROP_ID_COUNT;

const PropModel *find_prop_model(const char *id);
// The plain box drawn for a prop without an ID.
GeneratedObject genmesh_generate_prop();
