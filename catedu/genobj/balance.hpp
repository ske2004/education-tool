#pragma once
#include "catedu/scene/balance_puzzle.hpp"
#include "generator.hpp"

// The beam and the weights of a balance, on the side that faces -Z. The player's
// weight waits on the shelf until it's hung somewhere.
GeneratedObject genmesh_generate_balance(const BalancePuzzle &puzzle);
