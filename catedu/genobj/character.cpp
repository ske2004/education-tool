#include "character.hpp"
#include "construct.hpp"

#define MAX_SWING_DEG 45.0f
// Tiles walked in a cycle of two footsteps
#define CYCLE_LENGTH 1.6f
// The player runs so fast that their legs would be a blur without a limit.
#define MAX_STRIDE_PER_STEP 0.33f
// Moving this far in a step is running.
#define RUN_DISTANCE 0.12f

void CharacterMotion::face(Vector2 direction)
{
    if (vector2_length(direction) > 0.0001f)
    {
        heading = atan2f(direction.x, direction.y) * MATH_RAD_TO_DEG;
    }
}

void CharacterMotion::advance()
{
    float distance = vector2_length(moved);
    face(moved);
    moved = {0, 0};

    // Turn the shorter way around.
    float turn = remainderf(heading - facing, 360.0f);
    facing = remainderf(facing + turn * 0.2f, 360.0f);

    float target =
        distance > 0 ? clamp(distance / RUN_DISTANCE, 0.6f, 1.0f) : 0.0f;
    walk += (target - walk) * 0.2f;
    stride = fmodf(
        stride + min(distance / CYCLE_LENGTH * MATH_TAU, MAX_STRIDE_PER_STEP),
        MATH_TAU);
}

CharacterPose CharacterPose::create(const CharacterMotion &motion, float height)
{
    float lift = clamp(height / 0.5f, 0.0f, 1.0f);
    float swing =
        sinf(motion.stride) * motion.walk * MAX_SWING_DEG * MATH_DEG_TO_RAD;
    return {lerp(swing, 0.45f, lift), lift};
}

float character_ground_offset(float leg_length, float leg_width, float swing)
{
    // The lowest corner of the foot, below the hip
    float reach =
        leg_length * cosf(swing) + leg_width / 2 * fabsf(sinf(swing));
    return reach - leg_length;
}

Matrix4 character_matrix(const CharacterMotion &motion)
{
    return Matrix4::rotate_y(-motion.facing * MATH_DEG_TO_RAD);
}

GeneratedObject genmesh_generate_person(Color shirt, Color trousers,
                                        CharacterPose pose)
{
    const Color skin = Color::hex(0xffccaaFF);
    const Color eyes = Color::hex(0x2a2a33FF);
    GeneratedObject person = {};
    float ground = character_ground_offset(0.6f, 0.3f, pose.swing);

    auto part = [&](Vector3 size, Vector3 at, Color color) {
        at.y += ground;
        person.push_colored_box(
            box3_translate(construct_box(Baseline::Bottom, size), at), color,
            true);
    };

    for (float side : {-1.0f, 1.0f})
    {
        // Each arm swings against the leg on its side.
        part({0.3f, 0.6f, 0.3f}, {0.2f * side, 0, 0}, trousers);
        person.swing_last({0, 0.6f + ground, 0}, pose.swing * side);

        part({0.25f, 0.7f, 0.25f}, {0.525f * side, 0.7f, 0}, skin);
        person.swing_last({0, 1.3f + ground, 0},
                          lerp(-pose.swing * side, 2.6f, pose.lift));

        part({0.08f, 0.13f, 0.02f}, {0.14f * side, 1.68f, 0.305f}, eyes);
    }

    part({0.8f, 0.8f, 0.4f}, {0, 0.6f, 0}, shirt);
    part({0.6f, 0.6f, 0.6f}, {0, 1.4f, 0}, skin);

    return person;
}
