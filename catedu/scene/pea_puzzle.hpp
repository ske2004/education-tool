#pragma once
#include "catedu/core/math/random.hpp"

enum
{
    PEA_PUZZLES = 5,
    // The first ones ask about the children, and the rest about a parent.
    PEA_PREDICTIONS = 3
};

// Puzzles about how pea plants inherit the color of their flowers, like the ones
// that Gregor Mendel grew. Every plant has two genes, and gets one from each
// parent. A purple gene hides a white one.
struct PeaPuzzle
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
    // How many of the two genes of each parent are purple. Each row of children
    // gets a gene of the left parent, and each column one of the top parent.
    int left, top;
    bool solved;
    // A bit for each wrong answer that the player tried
    unsigned wrong;
    int first_tries;
    // Goes from 0 to 1 as the answer shows up.
    float bloom;

    Random random;

    static PeaPuzzle create(unsigned seed);

    // Whether the player looks for the genes of the left parent, rather than for
    // the number of purple children.
    bool about_parent() const;
    // Answers go from 0 to one less than this.
    int choice_count() const;
    int answer() const;

    // Whether one of the two genes of a parent is purple
    static bool gene(int purple_genes, int index);
    bool child_purple(int row, int column) const;
    int purple_children() const;

    void pick(int choice);
    // Goes on from the example or from a solved puzzle.
    void next();
    void advance(float seconds);

private:
    void make_puzzle();
};

// How many of the four children are purple
int count_purple_children(int left, int top);
