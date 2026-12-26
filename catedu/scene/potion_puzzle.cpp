#include "potion_puzzle.hpp"
#include <math.h>
#include <stdlib.h>

#define MIXING_SECONDS 1.2f

static const Mystery MYSTERIES[] = {{"Vinegar", -2},     {"Soapy water", 1},
                                    {"Orange juice", -1}, {"Plain water", 0},
                                    {"Washing soda", 2}};
static const int MYSTERY_COUNT = sizeof(MYSTERIES) / sizeof(MYSTERIES[0]);

PotionPuzzle PotionPuzzle::create(unsigned seed)
{
    PotionPuzzle puzzle = {};
    puzzle.random = Random::create(seed);
    puzzle.solved = true;
    puzzle.mixing = 1;
    return puzzle;
}

bool PotionPuzzle::about_mystery() const
{
    return stage == Stage::puzzle && (number == 1 || number == 3);
}

bool PotionPuzzle::fizzes() const
{
    return last_level * last_spoon < 0;
}

void PotionPuzzle::add(int spoon)
{
    // The one before has to be mixed in first.
    if (stage != Stage::puzzle || about_mystery() || solved || mixing < 1)
    {
        return;
    }

    last_level = level;
    last_spoon = spoon;
    mixing = 0;
    spoons++;
    if (abs(level + spoon) <= POTION_REACH)
    {
        level += spoon;
    }
    if (level == target)
    {
        solved = true;
        perfect += spoons == needed;
    }
}

int PotionPuzzle::answer() const
{
    return mystery.level < 0 ? 0 : mystery.level > 0 ? 2 : 1;
}

void PotionPuzzle::pick(int choice)
{
    if (!about_mystery() || solved || choice < 0 || choice > 2)
    {
        return;
    }

    if (choice == answer())
    {
        solved = true;
        perfect += wrong == 0;
    }
    else
    {
        wrong |= 1u << choice;
    }
}

void PotionPuzzle::make_puzzle()
{
    int side = random.range(0, 1) * 2 - 1;
    Mystery last = mystery;
    mystery = {};
    level = target = 0;
    switch (number)
    {
    case 0: // Away from purple
        target = side * POTION_REACH;
        break;
    case 2: // Back to purple
        level = side * POTION_REACH;
        break;
    case 4: // All the way to the other side
        level = side * POTION_REACH;
        target = -level;
        break;
    default:
        do
        {
            mystery = MYSTERIES[random.range(0, MYSTERY_COUNT - 1)];
        } while (mystery.name == last.name);
        level = target = mystery.level;
        break;
    }
    if (!about_mystery())
    {
        mystery = last;
    }
    needed = abs(target - level);
    spoons = 0;
    solved = false;
    wrong = 0;
    last_spoon = 0;
    last_level = level;
    mixing = 1;
}

void PotionPuzzle::next()
{
    if (stage == Stage::example)
    {
        stage = Stage::puzzle;
        make_puzzle();
    }
    else if (stage == Stage::puzzle && solved)
    {
        if (number + 1 == POTION_PUZZLES)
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

void PotionPuzzle::advance(float seconds)
{
    mixing = fminf(mixing + seconds / MIXING_SECONDS, 1);
}
