#include "molecules.hpp"
#include "chalk.hpp"
#include <math.h>

// The board's surface is at -0.015.
#define ATOM_Z -0.03f
#define ROW_SPACING 0.1f
#define MOLECULE_Y 0.8f
#define FORMULA_Y 1.09f
#define FORMULA_SIZE 0.8f

struct AtomLook
{
    char letter;
    float radius;
    unsigned color, letter_color;
};

static const AtomLook ATOM_LOOKS[ATOM_KIND_COUNT] = {
    {'H', 0.044f, 0xF4F4F4FF, 0x26262EFF},
    {'C', 0.06f, 0x7A7F88FF, 0xFFFFFFFF},
    {'N', 0.06f, 0x4A7BE8FF, 0xFFFFFFFF},
    {'O', 0.06f, 0xE04B42FF, 0xFFFFFFFF},
};

static void push_formula(GeneratedObject &object, const char *formula)
{
    const float SMALL = FORMULA_SIZE * 0.6f;
    float width = 0;
    for (const char *c = formula; *c; c++)
    {
        width += (*c <= '9' ? SMALL : FORMULA_SIZE) * 0.14f;
    }

    float x = -width / 2;
    for (const char *c = formula; *c; c++)
    {
        bool digit = *c <= '9';
        float size = digit ? SMALL : FORMULA_SIZE;
        object.push_model(chalk_model(*c),
                          {x + size * 0.07f, FORMULA_Y - (digit ? 0.04f : 0),
                           -0.022f},
                          Color::hex(0xFFFFFFFF), size);
        x += size * 0.14f;
    }
}

GeneratedObject genmesh_generate_molecules(const MoleculePuzzle &puzzle)
{
    GeneratedObject object = {};
    if (puzzle.finished())
    {
        // All the atoms, and how many molecules were right on the first try
        char score = '0' + puzzle.first_tries;
        object.push_model(chalk_model(score), {0, 0.96f, -0.022f},
                          Color::hex(0x9CF29CFF), 2.0f);
        for (int i = 0; i < ATOM_KIND_COUNT; i++)
        {
            object.push_model("atom", {(i - 1.5f) * 0.16f, 0.66f, ATOM_Z},
                              Color::hex(ATOM_LOOKS[i].color), 0.06f);
        }
        return object;
    }

    const Molecule &molecule = MOLECULES[puzzle.number];
    if (molecule.formula_given || puzzle.built)
    {
        push_formula(object, molecule.formula);
    }

    // Atoms slow down as they get to their places.
    float left = 1 - puzzle.assembled;
    float moved = 1 - left * left * left;

    if (puzzle.built && puzzle.assembled >= 1)
    {
        for (int i = 0; i < molecule.bond_count; i++)
        {
            const auto &bond = molecule.bonds[i];
            Vector2 from = {molecule.atoms[bond.from].x,
                            molecule.atoms[bond.from].y};
            Vector2 to = {molecule.atoms[bond.to].x, molecule.atoms[bond.to].y};
            Vector2 way = to - from;
            float length = vector2_length(way);
            Vector2 aside = {-way.y / length, way.x / length};
            for (int line = 0; line < bond.order; line++)
            {
                float offset = (line - (bond.order - 1) / 2.0f) * 0.045f;
                Vector2 middle = (from + to) * 0.5f + aside * offset;
                Vector3 position = {middle.x, MOLECULE_Y + middle.y, ATOM_Z};
                object.push_model("bond", position, Color::hex(0xC8CCD2FF),
                                  length);
                object.tilt_last(position, atan2f(way.y, way.x));
            }
        }
    }

    for (int i = 0; i < puzzle.atom_count; i++)
    {
        const AtomLook &look = ATOM_LOOKS[(int)puzzle.atoms[i]];
        Vector3 position = {(i - (puzzle.atom_count - 1) / 2.0f) * ROW_SPACING,
                            MOLECULE_Y, ATOM_Z};
        if (puzzle.built)
        {
            const auto &place = molecule.atoms[puzzle.place_of(i)];
            Vector3 target = {place.x, MOLECULE_Y + place.y, ATOM_Z};
            position = position + (target - position) * moved;
        }
        object.push_model("atom", position, Color::hex(look.color), look.radius);
        object.push_model(chalk_model(look.letter),
                          position - Vector3{0, 0, look.radius + 0.004f},
                          Color::hex(look.letter_color), look.radius * 6.5f);
    }
    return object;
}
