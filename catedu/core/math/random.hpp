#pragma once

// A small random generator that gives the same numbers for the same seed
struct Random
{
    unsigned state;

    static Random create(unsigned seed)
    {
        // Xorshift never leaves 0.
        return {seed ? seed : 1};
    }

    // A number from min to max, both included
    int range(int min, int max)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return min + (int)(state % (unsigned)(max - min + 1));
    }
};
