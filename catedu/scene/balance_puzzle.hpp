#pragma once
#include "catedu/core/math/random.hpp"

enum
{
    BALANCE_PUZZLES = 5,
    BALANCE_STEPS = 5
};

struct HangingWeight
{
    // In kilograms
    int mass;
    // How many steps from the middle of the beam it hangs
    int distance;
};

// Puzzles about levers. Weights hang on the left side of a beam, and the player
// finds where to hang another one on the right to balance them.
struct BalancePuzzle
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
    HangingWeight left[2];
    int left_count;
    // The player's weight. Its distance is 0 until it hangs somewhere.
    HangingWeight right;
    int tries;
    int first_tries;

    // How far the beam is turned in radians, positive when the right side is
    // up, and how fast it turns.
    float angle, speed;

    Random random;

    static BalancePuzzle create(unsigned seed);

    // How much more the right side pulls than the left one
    int difference() const;
    // Whether the beam has stopped moving.
    bool settled() const;
    bool solved() const;

    void hang(int distance);
    // Goes on from the example or from a solved puzzle.
    void next();
    void advance(float seconds);

private:
    void make_puzzle();
    float resting_angle() const;
};
