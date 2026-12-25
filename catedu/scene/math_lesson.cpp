#include "math_lesson.hpp"
#include <algorithm>

int Sum::answer() const
{
    switch (kind)
    {
    case SumKind::add:
        return a + b;
    case SumKind::subtract:
        return a - b;
    case SumKind::multiply:
        return a * b;
    }
    return 0;
}

MathLesson MathLesson::create(unsigned seed)
{
    MathLesson lesson = {};
    // Xorshift never leaves 0.
    lesson.random_state = seed ? seed : 1;
    return lesson;
}

int MathLesson::random(int min, int max)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return min + (int)(random_state % (unsigned)(max - min + 1));
}

void MathLesson::start(SumKind kind)
{
    static const Sum EXAMPLES[SUM_KIND_COUNT] = {
        {SumKind::add, 3, 2},
        {SumKind::subtract, 5, 2},
        {SumKind::multiply, 3, 4},
    };

    *this = create(random_state);
    stage = Stage::example;
    sum = EXAMPLES[(int)kind];
    solved = true;
    dots = true;
}

Sum MathLesson::make_sum()
{
    bool easy = question < 2;
    Sum result = {sum.kind, 0, 0};
    switch (sum.kind)
    {
    case SumKind::add:
        result.a = random(easy ? 1 : 3, easy ? 5 : 10);
        result.b = random(easy ? 1 : 3, easy ? 5 : 10);
        break;
    case SumKind::subtract:
        result.a = random(easy ? 3 : 8, easy ? 10 : 20);
        result.b = random(1, std::min(result.a - 1, 10));
        break;
    case SumKind::multiply:
        result.a = random(2, easy ? 5 : 10);
        result.b = random(2, easy ? 5 : 10);
        break;
    }
    return result;
}

void MathLesson::ask()
{
    bool repeated;
    do
    {
        sum = make_sum();
        repeated = false;
        for (int i = 0; i < question; i++)
        {
            repeated |= asked[i].a == sum.a && asked[i].b == sum.b;
        }
    } while (repeated);
    asked[question] = sum;

    // Answers that a small mistake leads to, such as counting one row too many
    int answer = sum.answer();
    int row = sum.kind == SumKind::multiply ? sum.a : 1;
    int column = sum.kind == SumKind::multiply ? sum.b : 2;
    int mistakes[] = {answer + row,    answer - row, answer + column,
                      answer - column, answer + 1,   answer + 3};
    int count = 0;
    choices[count++] = answer;
    while (count < LESSON_CHOICES)
    {
        int mistake = mistakes[random(0, 5)];
        if (mistake >= 0 &&
            std::find(choices, choices + count, mistake) == choices + count)
        {
            choices[count++] = mistake;
        }
    }
    std::sort(choices, choices + LESSON_CHOICES);

    wrong = 0;
    solved = false;
    dots = false;
}

void MathLesson::next()
{
    if (stage == Stage::example)
    {
        stage = Stage::question;
        question = 0;
        ask();
    }
    else if (stage == Stage::question && solved)
    {
        if (question + 1 == LESSON_QUESTIONS)
        {
            stage = Stage::finished;
        }
        else
        {
            question++;
            ask();
        }
    }
}

void MathLesson::pick(int choice)
{
    if (stage != Stage::question || solved)
    {
        return;
    }

    if (choices[choice] == sum.answer())
    {
        solved = true;
        first_tries += wrong == 0;
    }
    else
    {
        wrong |= 1u << choice;
        dots = true;
    }
}
