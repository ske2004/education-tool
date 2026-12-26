#pragma once
#include "catedu/core/math/random.hpp"

enum
{
    POTION_PUZZLES = 5,
    // The potion goes from this many spoons of acid to as many of base.
    POTION_REACH = 2,
    POTION_COLORS = POTION_REACH * 2 + 1
};

// Something that somebody poured into the cauldron
struct Mystery
{
    // The text it starts a sentence with
    const char *name;
    // The color it gives the potion, see `PotionPuzzle::level`
    int level;
};

// Puzzles about red cabbage juice, which changes its color with acids and
// bases. The player either mixes a color, or tells from the color whether
// something is an acid or a base.
struct PotionPuzzle
{
    enum class Stage
    {
        example,
        puzzle,
        finished
    };

    Stage stage;
    // From 0
    int number;
    // How many spoons of base are in the potion, less than 0 for acid. An acid
    // and a base cancel out, so it's neutral at 0.
    int level;
    // What to mix, and how many spoons that takes at least
    int target, needed;
    int spoons;
    // What's in the potion when the player has to tell what it is
    Mystery mystery;
    bool solved;
    // A bit for each wrong answer about the mystery
    unsigned wrong;
    // How many puzzles were solved without a mistake
    int perfect;

    // The last spoon: 1 for base and -1 for acid. It falls in as `mixing` goes
    // from 0 to 1, and the color changes from that of `last_level`.
    int last_spoon, last_level;
    float mixing;

    Random random;

    static PotionPuzzle create(unsigned seed);

    bool about_mystery() const;
    // Whether the last spoon met its opposite, which makes bubbles.
    bool fizzes() const;

    // Adds a spoon: 1 of baking soda or -1 of lemon juice.
    void add(int spoon);
    // Picks what the mystery is: 0 for an acid, 1 for neutral and 2 for a base.
    int answer() const;
    void pick(int choice);
    // Goes on from the example or from a solved puzzle.
    void next();
    void advance(float seconds);

private:
    void make_puzzle();
};
