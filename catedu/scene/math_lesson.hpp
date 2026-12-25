#pragma once

enum class SumKind
{
    add,
    subtract,
    multiply
};

enum
{
    SUM_KIND_COUNT = 3,
    LESSON_QUESTIONS = 5,
    LESSON_CHOICES = 4
};

struct Sum
{
    SumKind kind;
    int a, b;

    int answer() const;
};

// A short lesson on one kind of sums: an example first, and then questions that
// get harder.
struct MathLesson
{
    enum class Stage
    {
        picking,
        example,
        question,
        finished
    };

    Stage stage;
    // The example, or the current question
    Sum sum;
    // From 0
    int question;
    int choices[LESSON_CHOICES];
    // A bit for each choice that turned out to be wrong.
    unsigned wrong;
    // Whether the current question was answered.
    bool solved;
    // Whether to draw dots that can be counted.
    bool dots;
    // How many questions were answered on the first try.
    int first_tries;

    Sum asked[LESSON_QUESTIONS];
    unsigned random_state;

    // The seed decides which questions come up.
    static MathLesson create(unsigned seed);

    void start(SumKind kind);
    // Goes on from the example or from a question that was answered.
    void next();
    void pick(int choice);

private:
    int random(int min, int max);
    Sum make_sum();
    void ask();
};
