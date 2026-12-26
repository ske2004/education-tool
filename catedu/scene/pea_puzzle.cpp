#include "pea_puzzle.hpp"
#include <math.h>

#define BLOOM_SECONDS 1.6f

PeaPuzzle PeaPuzzle::create(unsigned seed)
{
    PeaPuzzle puzzle = {};
    puzzle.random = Random::create(seed);
    puzzle.left = 2;
    puzzle.top = 0;
    puzzle.solved = true;
    return puzzle;
}

bool PeaPuzzle::about_parent() const
{
    return stage == Stage::puzzle && number >= PEA_PREDICTIONS;
}

int PeaPuzzle::choice_count() const
{
    return about_parent() ? 3 : 5;
}

int PeaPuzzle::answer() const
{
    return about_parent() ? left : purple_children();
}

bool PeaPuzzle::gene(int purple_genes, int index)
{
    return index < purple_genes;
}

int count_purple_children(int left, int top)
{
    int count = 0;
    for (int i = 0; i < 4; i++)
    {
        count += PeaPuzzle::gene(left, i / 2) || PeaPuzzle::gene(top, i % 2);
    }
    return count;
}

bool PeaPuzzle::child_purple(int row, int column) const
{
    return gene(left, row) || gene(top, column);
}

int PeaPuzzle::purple_children() const
{
    return count_purple_children(left, top);
}

void PeaPuzzle::pick(int choice)
{
    if (stage != Stage::puzzle || solved || choice < 0 ||
        choice >= choice_count())
    {
        return;
    }

    if (choice == answer())
    {
        solved = true;
        first_tries += wrong == 0;
    }
    else
    {
        wrong |= 1u << choice;
    }
}

void PeaPuzzle::make_puzzle()
{
    int last_left = left, last_top = top;
    switch (number)
    {
    case 0: // Half of them
        left = random.range(0, 1);
        top = 1 - left;
        break;
    case 1: // The famous one, 3 of 4
        left = top = 1;
        break;
    case 2: // All or none
        left = random.range(0, 1) * 2;
        top = left ? 1 : 0;
        break;
    default:
        // The other parent needs a white gene, or else all the children are
        // purple whatever the left one has.
        do
        {
            left = random.range(0, 2);
            top = random.range(0, 1);
        } while (left == last_left && top == last_top);
        break;
    }
    solved = false;
    wrong = 0;
    bloom = 0;
}

void PeaPuzzle::next()
{
    if (stage == Stage::example)
    {
        stage = Stage::puzzle;
        number = 0;
        make_puzzle();
    }
    else if (stage == Stage::puzzle && solved)
    {
        if (number + 1 == PEA_PUZZLES)
        {
            stage = Stage::finished;
        }
        else
        {
            number++;
            make_puzzle();
        }
    }
}

void PeaPuzzle::advance(float seconds)
{
    if (solved)
    {
        bloom = fminf(bloom + seconds / BLOOM_SECONDS, 1);
    }
}
