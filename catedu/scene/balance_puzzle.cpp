#include "balance_puzzle.hpp"
#include <math.h>

#define MAX_ANGLE 0.17f
#define ANGLE_PER_UNIT 0.045f
#define STIFFNESS 60.0f
#define DAMPING 7.0f

BalancePuzzle BalancePuzzle::create(unsigned seed)
{
    BalancePuzzle puzzle = {};
    puzzle.random = Random::create(seed);
    puzzle.left[0] = {2, 2};
    puzzle.left_count = 1;
    puzzle.right = {1, 4};
    return puzzle;
}

int BalancePuzzle::difference() const
{
    int result = right.mass * right.distance;
    for (int i = 0; i < left_count; i++)
    {
        result -= left[i].mass * left[i].distance;
    }
    return result;
}

float BalancePuzzle::resting_angle() const
{
    return fminf(fmaxf(-difference() * ANGLE_PER_UNIT, -MAX_ANGLE), MAX_ANGLE);
}

bool BalancePuzzle::settled() const
{
    return fabsf(angle - resting_angle()) < 0.01f && fabsf(speed) < 0.05f;
}

bool BalancePuzzle::solved() const
{
    return stage == Stage::puzzle && right.distance && difference() == 0;
}

void BalancePuzzle::advance(float seconds)
{
    speed += ((resting_angle() - angle) * STIFFNESS - speed * DAMPING) * seconds;
    angle += speed * seconds;
}

void BalancePuzzle::hang(int distance)
{
    if (stage != Stage::puzzle || solved() || distance == right.distance)
    {
        return;
    }

    right.distance = distance;
    tries++;
    if (solved() && tries == 1)
    {
        first_tries++;
    }
}

void BalancePuzzle::make_puzzle()
{
    HangingWeight last = left[0];
    left_count = number < 3 ? 1 : 2;
    int pull;
    int answer;
    bool good;
    do
    {
        right.mass = random.range(1, 5);
        answer = random.range(1, BALANCE_STEPS);
        pull = 0;
        for (int i = 0; i < left_count; i++)
        {
            left[i] = {random.range(1, 5), random.range(1, BALANCE_STEPS)};
            pull += left[i].mass * left[i].distance;
        }

        good = pull == right.mass * answer;
        // The first one only needs the same distance, and the others don't
        // work that way.
        good &= (left[0].mass == right.mass) == (number == 0);
        good &= left[0].mass != last.mass || left[0].distance != last.distance;
        if (left_count == 2)
        {
            // They'd touch when they're next to each other.
            good &= left[1].distance - left[0].distance >= 2;
        }
    } while (!good);

    right.distance = 0;
    tries = 0;
}

void BalancePuzzle::next()
{
    if (stage == Stage::example)
    {
        stage = Stage::puzzle;
        number = 0;
        make_puzzle();
    }
    else if (solved())
    {
        if (number + 1 == BALANCE_PUZZLES)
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
