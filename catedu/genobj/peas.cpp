#include "peas.hpp"
#include "chalk.hpp"
#include <math.h>

// These have to match pea_board in scripts/models/build.py.
#define SIGN_Z -0.022f
#define FLOWER_Z -0.03f
static const float COLUMNS[] = {-0.04f, 0.24f};
static const float ROWS[] = {0.85f, 0.65f};

#define FLOWER_SIZE 0.062f
#define GENE_SIZE 0.02f

static void push_flower(GeneratedObject &object, float x, float y, bool purple,
                        float size)
{
    if (size > 0)
    {
        object.push_model("pea_flower", {x, y, FLOWER_Z},
                          Color::hex(purple ? 0xB45CE6FF : 0xFFFFFFFF),
                          FLOWER_SIZE * size);
        object.push_model("pea_flower_leaf", {x, y, FLOWER_Z},
                          Color::hex(0xFFFFFFFF), FLOWER_SIZE * size);
    }
}

static void push_gene(GeneratedObject &object, float x, float y, bool purple)
{
    object.push_model("atom", {x, y, SIGN_Z},
                      Color::hex(purple ? 0xB45CE6FF : 0xFFFFFFFF), GENE_SIZE);
}

static void push_question(GeneratedObject &object, float x, float y, float size)
{
    object.push_model("chalk_question", {x, y, SIGN_Z}, Color::hex(0xFFE066FF),
                      size);
}

GeneratedObject genmesh_generate_peas(const PeaPuzzle &puzzle)
{
    GeneratedObject object = {};
    if (puzzle.stage == PeaPuzzle::Stage::finished)
    {
        object.push_model("pea_board_empty", {0, 0, 0});
        object.push_model(chalk_model('0' + puzzle.first_tries),
                          {0, 0.96f, SIGN_Z}, Color::hex(0x9CF29CFF), 2.0f);
        // Three purple ones and a white one, like in Mendel's garden
        for (int i = 0; i < 4; i++)
        {
            push_flower(object, (i - 1.5f) * 0.16f, 0.67f, i < 3, 1);
        }
        return object;
    }

    object.push_model("pea_board", {0, 0, 0});
    bool about_parent = puzzle.about_parent();
    bool left_known = !about_parent || puzzle.solved;

    push_flower(object, (COLUMNS[0] + COLUMNS[1]) / 2, 1.13f, puzzle.top > 0, 1);
    if (left_known)
    {
        push_flower(object, -0.34f, (ROWS[0] + ROWS[1]) / 2, puzzle.left > 0, 1);
    }
    else
    {
        push_question(object, -0.34f, (ROWS[0] + ROWS[1]) / 2, 0.8f);
    }
    object.push_model("chalk_times", {-0.3f, 1.08f, SIGN_Z},
                      Color::hex(0xFFFFFFFF), 0.8f);

    for (int i = 0; i < 2; i++)
    {
        push_gene(object, COLUMNS[i], 0.99f, PeaPuzzle::gene(puzzle.top, i));
        if (left_known)
        {
            push_gene(object, -0.215f, ROWS[i], PeaPuzzle::gene(puzzle.left, i));
        }
        else
        {
            push_question(object, -0.215f, ROWS[i], 0.45f);
        }
    }

    for (int i = 0; i < 4; i++)
    {
        int row = i / 2, column = i % 2;
        float x = COLUMNS[column], y = ROWS[row];

        // The genes of the children are a hint after a wrong prediction.
        if (puzzle.solved || (!about_parent && puzzle.wrong))
        {
            push_gene(object, x - 0.028f, y - 0.065f,
                      PeaPuzzle::gene(puzzle.left, row));
            push_gene(object, x + 0.028f, y - 0.065f,
                      PeaPuzzle::gene(puzzle.top, column));
        }

        if (about_parent)
        {
            push_flower(object, x, y + 0.025f, puzzle.child_purple(row, column),
                        1);
        }
        else if (puzzle.solved)
        {
            // They bloom one after another.
            float size = fminf(fmaxf(puzzle.bloom * 4 - i, 0), 1);
            push_flower(object, x, y + 0.025f, puzzle.child_purple(row, column),
                        size * (2 - size));
        }
        else
        {
            push_question(object, x, y + 0.025f, 0.6f);
        }
    }
    return object;
}
