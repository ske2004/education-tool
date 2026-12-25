#pragma once
#include "catedu/scene/molecule_puzzle.hpp"
#include "generator.hpp"

// The atoms on a molecule board, on the side that faces -Z.
GeneratedObject genmesh_generate_molecules(const MoleculePuzzle &puzzle);
