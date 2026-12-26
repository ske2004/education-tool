#pragma once
#include "catedu/scene/pea_puzzle.hpp"
#include "generator.hpp"

// A slate with two parent plants and the square of their children, on the side
// that faces -Z.
GeneratedObject genmesh_generate_peas(const PeaPuzzle &puzzle);
