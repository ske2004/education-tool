#pragma once
#include "catedu/scene/potion_puzzle.hpp"
#include "generator.hpp"

// The color of red cabbage juice, from pink with acid to green with base.
// `level` is the same as in `PotionPuzzle`.
Color potion_color(float level);

// The juice in a cauldron, and a row of glasses behind it with every color it
// can have. A star floats over the one to mix. The front faces -Z.
GeneratedObject genmesh_generate_potion(const PotionPuzzle &puzzle);
