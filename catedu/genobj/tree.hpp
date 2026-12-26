#pragma once

#include "catedu/genobj/generator.hpp"

// `look` picks a linden, a birch or a spruce, and its shade.
GeneratedObject genmesh_generate_tree(unsigned look = 0);
// How far trees and tall grass are turned, in radians
float plant_turn(unsigned look);
