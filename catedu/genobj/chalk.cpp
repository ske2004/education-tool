#include "chalk.hpp"
#include <cassert>
#include <cstdio>
#include <math.h>

// The board's surface is at -0.015, and the signs are 0.0075 thick on each side.
#define CHALK_Z -0.022f
#define SUM_Y 1.07f
#define SUM_MAX_SIZE 1.3f
#define SUM_MAX_WIDTH 0.8f
// Where the dots go, between the sum and the tray
#define DOTS_Y 0.77f
#define DOTS_HEIGHT 0.36f
#define DOT_SPACING 0.07f

#define CHALK_WHITE 0xFFFFFFFF
#define CHALK_YELLOW 0xFFE066FF
#define CHALK_BLUE 0x8FD3FFFF
#define CHALK_RED 0xFF8A80FF
#define CHALK_GREEN 0x9CF29CFF
#define CHALK_FADED 0x8A9A90FF

const char *chalk_model(char sign)
{
    static const char *const DIGITS[] = {
        "chalk_0", "chalk_1", "chalk_2", "chalk_3", "chalk_4",
        "chalk_5", "chalk_6", "chalk_7", "chalk_8", "chalk_9"};
    switch (sign)
    {
    case '+':
        return "chalk_plus";
    case '-':
        return "chalk_minus";
    case '*':
        return "chalk_times";
    case '=':
        return "chalk_equals";
    case '?':
        return "chalk_question";
    case 'H':
        return "chalk_h";
    case 'C':
        return "chalk_c";
    case 'N':
        return "chalk_n";
    case 'O':
        return "chalk_o";
    }
    assert(sign >= '0' && sign <= '9');
    return DIGITS[sign - '0'];
}

static float sign_width(char sign)
{
    return sign == '+' || sign == '-' || sign == '*' || sign == '=' ? 0.15f
                                                                    : 0.115f;
}

float chalk_width(const char *text, float size)
{
    float width = 0;
    for (; *text; text++)
    {
        width += sign_width(*text) * size;
    }
    return width;
}

float chalk_write(GeneratedObject &object, const char *text, float left,
                  float y, float size, Color color)
{
    for (; *text; text++)
    {
        float width = sign_width(*text) * size;
        object.push_model(chalk_model(*text), {left + width / 2, y, CHALK_Z},
                          color, size);
        left += width;
    }
    return left;
}

static void push_dot(GeneratedObject &object, float x, float y, float spacing,
                     unsigned color)
{
    object.push_model("chalk_dot", {x, y, CHALK_Z}, Color::hex(color),
                      spacing * 0.32f);
}

// Rows of up to 5 dots around a middle
static void push_group(GeneratedObject &object, int count, float x,
                       unsigned color)
{
    int rows = (count + 4) / 5;
    int columns = count < 5 ? count : 5;
    for (int i = 0; i < count; i++)
    {
        push_dot(object, x + (i % 5 - (columns - 1) / 2.0f) * DOT_SPACING,
                 DOTS_Y + ((rows - 1) / 2.0f - i / 5) * DOT_SPACING,
                 DOT_SPACING, color);
    }
}

static void push_dots(GeneratedObject &object, const Sum &sum)
{
    switch (sum.kind)
    {
    case SumKind::add:
        push_group(object, sum.a, -0.21f, CHALK_YELLOW);
        push_group(object, sum.b, 0.21f, CHALK_BLUE);
        break;
    case SumKind::subtract: {
        int columns = sum.a < 10 ? sum.a : 10;
        int rows = (sum.a + 9) / 10;
        for (int i = 0; i < sum.a; i++)
        {
            float x = (i % 10 - (columns - 1) / 2.0f) * DOT_SPACING;
            float y = DOTS_Y + ((rows - 1) / 2.0f - i / 10) * 1.4f * DOT_SPACING;
            bool crossed = i >= sum.a - sum.b;
            push_dot(object, x, y, DOT_SPACING,
                     crossed ? CHALK_FADED : CHALK_YELLOW);
            if (crossed)
            {
                // In front of the dot
                object.push_model("chalk_times", {x, y, CHALK_Z - 0.01f},
                                  Color::hex(CHALK_RED), 0.85f);
            }
        }
        break;
    }
    case SumKind::multiply: {
        float spacing = fminf(DOT_SPACING, DOTS_HEIGHT / sum.a);
        for (int row = 0; row < sum.a; row++)
        {
            for (int column = 0; column < sum.b; column++)
            {
                push_dot(object, (column - (sum.b - 1) / 2.0f) * spacing,
                         DOTS_Y + ((sum.a - 1) / 2.0f - row) * spacing, spacing,
                         row % 2 ? CHALK_BLUE : CHALK_YELLOW);
            }
        }
        break;
    }
    }
}

GeneratedObject genmesh_generate_lesson(const MathLesson &lesson)
{
    GeneratedObject object = {};

    if (lesson.stage == MathLesson::Stage::finished)
    {
        char score[16];
        snprintf(score, sizeof(score), "%d", lesson.first_tries);
        float size = 2.4f;
        chalk_write(object, score, -chalk_width(score, size) / 2, 0.95f, size,
                    Color::hex(CHALK_GREEN));
        // A dot for each question, faded when it took more tries
        for (int i = 0; i < LESSON_QUESTIONS; i++)
        {
            push_dot(object, (i - (LESSON_QUESTIONS - 1) / 2.0f) * 0.12f, 0.66f,
                     0.12f,
                     i < lesson.first_tries ? CHALK_GREEN : CHALK_FADED);
        }
        return object;
    }

    const Sum &sum = lesson.sum;
    char first[16], second[16], answer[16], whole[64];
    snprintf(first, sizeof(first), "%d", sum.a);
    snprintf(second, sizeof(second), "%d", sum.b);
    snprintf(answer, sizeof(answer), "%d", sum.answer());
    const char *sign = sum.kind == SumKind::add        ? "+"
                       : sum.kind == SumKind::subtract ? "-"
                                                       : "*";

    // There's room for the answer from the start, so the sum doesn't move when
    // it's filled in.
    snprintf(whole, sizeof(whole), "%s%s%s=%s", first, sign, second, answer);
    float size = fminf(SUM_MAX_SIZE, SUM_MAX_WIDTH / chalk_width(whole, 1));

    Color white = Color::hex(CHALK_WHITE);
    Color first_color = sum.kind == SumKind::multiply
                            ? white
                            : Color::hex(CHALK_YELLOW);
    Color second_color = sum.kind == SumKind::multiply ? white
                         : sum.kind == SumKind::add    ? Color::hex(CHALK_BLUE)
                                                       : Color::hex(CHALK_RED);

    float x = -chalk_width(whole, size) / 2;
    x = chalk_write(object, first, x, SUM_Y, size, first_color);
    x = chalk_write(object, sign, x, SUM_Y, size, white);
    x = chalk_write(object, second, x, SUM_Y, size, second_color);
    x = chalk_write(object, "=", x, SUM_Y, size, white);
    chalk_write(object, lesson.solved ? answer : "?", x, SUM_Y, size,
                lesson.solved ? Color::hex(CHALK_GREEN) : white);

    if (lesson.dots)
    {
        push_dots(object, sum);
    }
    return object;
}
