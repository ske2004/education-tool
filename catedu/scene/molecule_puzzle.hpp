#pragma once

enum class AtomKind
{
    hydrogen,
    carbon,
    nitrogen,
    oxygen
};

enum
{
    ATOM_KIND_COUNT = 4,
    MAX_ATOMS = 8,
    MAX_BONDS = 7,
    // The first one is the example.
    MOLECULE_COUNT = 6
};

extern const char *const ATOM_NAMES[ATOM_KIND_COUNT];
// How many bonds an atom makes
extern const int ATOM_BONDS[ATOM_KIND_COUNT];

struct Molecule
{
    const char *name;
    const char *formula;
    // Shown before it's built and after
    const char *clue, *fact;
    // Whether the formula is there from the start.
    bool formula_given;

    int atom_count;
    struct
    {
        AtomKind kind;
        // Relative to the middle of the molecule
        float x, y;
    } atoms[MAX_ATOMS];

    int bond_count;
    struct
    {
        int from, to;
        // 2 for a double bond
        int order;
    } bonds[MAX_BONDS];

    int count(AtomKind kind) const;
};

extern const Molecule MOLECULES[MOLECULE_COUNT];

// Puzzles about building molecules from atoms
struct MoleculePuzzle
{
    // Which molecule to build. MOLECULE_COUNT when all are done.
    int number;
    AtomKind atoms[MAX_ATOMS];
    int atom_count;
    bool built;
    // From 0 to 1, how close the atoms are to where they go in the molecule
    float assembled;
    // How many times the current one was tried
    int tries;
    int first_tries;
    // What was wrong when it was tried last. The kind only counts when
    // `mistake` isn't 0, which is positive when there's too much of it.
    int mistake;
    AtomKind mistaken_kind;

    static MoleculePuzzle create();

    bool finished() const;
    int count(AtomKind kind) const;
    void add(AtomKind kind);
    void take_back();
    // Builds the molecule if the atoms are right.
    void build();
    void next();
    void advance(float seconds);
    // Which atom of the molecule each of the player's atoms becomes, once built
    int place_of(int atom) const;
};
