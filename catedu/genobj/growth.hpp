#pragma once
#include "catedu/scene/plant_growth.hpp"
#include "generator.hpp"

// The plants in a garden bed, and its soil when it's wet.
GeneratedObject genmesh_generate_growth(const PlantGrowth &growth);
