#pragma once
#include "catedu/scene/math_lesson.hpp"
#include "generator.hpp"

// The model of a sign, which is one of the digits, + - * = ? or the letters of
// atoms: H C N O.
const char *chalk_model(char sign);

// How wide a text is when it's written with chalk. Spaces aren't needed.
float chalk_width(const char *text, float size);

// Writes a text on the side of a blackboard that faces -Z, relative to where the
// board stands. `left` is where the text starts and `y` is its middle. Returns
// where the text ends. Digits are 0.16 tall when `size` is 1.
float chalk_write(GeneratedObject &object, const char *text, float left,
                  float y, float size, Color color);

// What a lesson puts on the blackboard.
GeneratedObject genmesh_generate_lesson(const MathLesson &lesson);
