#include "molecule_puzzle.hpp"
#include <algorithm>
#include <cassert>

#define ASSEMBLY_SECONDS 0.8f

#define H AtomKind::hydrogen
#define C AtomKind::carbon
#define N AtomKind::nitrogen
#define O AtomKind::oxygen

const char *const ATOM_NAMES[ATOM_KIND_COUNT] = {"Hydrogen", "Carbon",
                                                 "Nitrogen", "Oxygen"};
const int ATOM_BONDS[ATOM_KIND_COUNT] = {1, 4, 3, 2};

const Molecule MOLECULES[MOLECULE_COUNT] = {
    {"Hydrogen gas", "H2",
     "",
     "Atoms join into molecules. Two hydrogen atoms make H2, the lightest gas "
     "of all.",
     true,
     2, {{H, -0.08f, 0}, {H, 0.08f, 0}},
     1, {{0, 1, 1}}},
    {"Water", "H2O",
     "Build water. The small 2 means two atoms of hydrogen.",
     "That's water! More than half of your body is made of it.",
     true,
     3, {{O, 0, 0.05f}, {H, -0.13f, -0.05f}, {H, 0.13f, -0.05f}},
     2, {{0, 1, 1}, {0, 2, 1}}},
    {"Carbon dioxide", "CO2",
     "Build carbon dioxide, the gas that you breathe out.",
     "That's carbon dioxide! Plants use it to grow. Each oxygen makes two bonds "
     "with the carbon.",
     true,
     3, {{C, 0, 0}, {O, -0.18f, 0}, {O, 0.18f, 0}},
     2, {{0, 1, 2}, {0, 2, 2}}},
    {"Ammonia", "NH3",
     "Nitrogen makes 3 bonds and hydrogen makes 1. Fill one nitrogen up with "
     "hydrogen.",
     "That's ammonia! It's used to make fertilizer that helps crops grow.",
     false,
     4, {{N, 0, 0.04f}, {H, -0.15f, 0}, {H, 0.15f, 0}, {H, 0, -0.12f}},
     3, {{0, 1, 1}, {0, 2, 1}, {0, 3, 1}}},
    {"Methane", "CH4",
     "Carbon makes 4 bonds and hydrogen makes 1. Fill one carbon up with "
     "hydrogen.",
     "That's methane! It's the main part of natural gas, and cows burp it too.",
     false,
     5, {{C, 0, 0}, {H, -0.15f, 0}, {H, 0.15f, 0}, {H, 0, 0.14f}, {H, 0, -0.14f}},
     4, {{0, 1, 1}, {0, 2, 1}, {0, 3, 1}, {0, 4, 1}}},
    {"Ethane", "C2H6",
     "Two carbons share one bond. Fill the rest of their 4 bonds with "
     "hydrogen.",
     "That's ethane! Chains of carbon like this one, only longer, make up "
     "candle wax and many plastics.",
     false,
     8, {{C, -0.085f, 0}, {C, 0.085f, 0}, {H, -0.235f, 0}, {H, 0.235f, 0},
         {H, -0.085f, 0.14f}, {H, -0.085f, -0.14f}, {H, 0.085f, 0.14f},
         {H, 0.085f, -0.14f}},
     7, {{0, 1, 1}, {0, 2, 1}, {1, 3, 1}, {0, 4, 1}, {0, 5, 1}, {1, 6, 1},
         {1, 7, 1}}},
};

int Molecule::count(AtomKind kind) const
{
    int result = 0;
    for (int i = 0; i < atom_count; i++)
    {
        result += atoms[i].kind == kind;
    }
    return result;
}

MoleculePuzzle MoleculePuzzle::create()
{
    MoleculePuzzle puzzle = {};
    puzzle.add(H);
    puzzle.add(H);
    puzzle.built = true;
    return puzzle;
}

bool MoleculePuzzle::finished() const
{
    return number == MOLECULE_COUNT;
}

int MoleculePuzzle::count(AtomKind kind) const
{
    return (int)std::count(atoms, atoms + atom_count, kind);
}

void MoleculePuzzle::add(AtomKind kind)
{
    if (!built && !finished() && atom_count < MAX_ATOMS)
    {
        atoms[atom_count++] = kind;
        mistake = 0;
    }
}

void MoleculePuzzle::take_back()
{
    if (!built && atom_count > 0)
    {
        atom_count--;
        mistake = 0;
    }
}

void MoleculePuzzle::build()
{
    if (built || finished() || atom_count == 0)
    {
        return;
    }

    tries++;
    mistake = 0;
    for (int i = 0; i < ATOM_KIND_COUNT && !mistake; i++)
    {
        mistaken_kind = (AtomKind)i;
        mistake = count(mistaken_kind) - MOLECULES[number].count(mistaken_kind);
    }
    if (!mistake)
    {
        built = true;
        first_tries += tries == 1;
    }
}

void MoleculePuzzle::next()
{
    if (built)
    {
        int next_number = number + 1;
        int score = first_tries;
        *this = {};
        number = next_number;
        first_tries = score;
    }
}

void MoleculePuzzle::advance(float seconds)
{
    if (built)
    {
        assembled = std::min(assembled + seconds / ASSEMBLY_SECONDS, 1.0f);
    }
}

int MoleculePuzzle::place_of(int atom) const
{
    assert(built);
    // The first oxygen goes to the first place for oxygen, and so on.
    int earlier = (int)std::count(atoms, atoms + atom, atoms[atom]);
    const Molecule &molecule = MOLECULES[number];
    for (int i = 0; i < molecule.atom_count; i++)
    {
        if (molecule.atoms[i].kind == atoms[atom] && earlier-- == 0)
        {
            return i;
        }
    }
    assert(false);
    return 0;
}
