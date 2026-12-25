#include "character.hpp"
#include <string.h>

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

float character_ground_offset(float leg_length, float heel, float toe,
                              float swing)
{
    // One foot points up with its heel down, and the other the opposite, so the
    // longer end is the lowest point.
    return leg_length * (cosf(swing) - 1) +
           max(heel, toe) * fabsf(sinf(swing));
}

Matrix4 character_matrix(const CharacterMotion &motion)
{
    return Matrix4::rotate_y(-motion.facing * MATH_DEG_TO_RAD);
}

static const Color SKINS[] = {
    Color::hex(0xFFD9BDFF), Color::hex(0xF2C09AFF), Color::hex(0xD79B6EFF),
    Color::hex(0xA86E48FF), Color::hex(0x74482EFF)};
static const Color HAIRS[] = {
    Color::hex(0x2B2320FF), Color::hex(0x5A3A26FF), Color::hex(0x8E5B32FF),
    Color::hex(0xDDB565FF), Color::hex(0xB3502BFF), Color::hex(0xB9B9BDFF)};
static const Color SHIRTS[] = {
    Color::hex(0xE4572EFF), Color::hex(0x3E9C5CFF), Color::hex(0xF2B134FF),
    Color::hex(0x7C5CC4FF), Color::hex(0xD9578FFF), Color::hex(0x4C86C6FF),
    Color::hex(0xECE7DBFF)};
static const Color TROUSERS[] = {
    Color::hex(0x39424EFF), Color::hex(0x2F4B73FF), Color::hex(0x6B5440FF),
    Color::hex(0x55604AFF)};
static const char *const HAIR_MODELS[] = {"hair_short", "hair_long", "hair_bun",
                                          "hair_curly"};

struct KnownPerson
{
    const char *id;
    PersonLook look;
};

static const KnownPerson KNOWN_PEOPLE[] = {
    {"Mayor",
     {SKINS[1], Color::hex(0xF4F4F4FF), Color::hex(0x2B2D3AFF),
      Color::hex(0x1F1F24FF), HAIRS[5], "hair_short", "hat_top", "person_tie"}},
    {"Engineer",
     {SKINS[3], Color::hex(0xF07F2EFF), Color::hex(0x34506EFF),
      Color::hex(0x5A4030FF), HAIRS[0], "hair_short", "hat_hard", nullptr}},
    {"Botanist",
     {SKINS[2], Color::hex(0xEFE3C2FF), Color::hex(0x6B5440FF),
      Color::hex(0x4B6B3FFF), HAIRS[1], "hair_long", "hat_straw",
      "person_apron", Color::hex(0x4E9A57FF)}},
    {"Librarian",
     {SKINS[4], Color::hex(0x7C5CC4FF), Color::hex(0x3A3550FF),
      Color::hex(0x2B2320FF), HAIRS[0], "hair_curly", "glasses", nullptr}},
    {"Teacher",
     {SKINS[0], Color::hex(0x2E9C94FF), Color::hex(0x39424EFF),
      Color::hex(0x6B3F22FF), HAIRS[4], "hair_bun", "glasses", nullptr}},
    {"Baker",
     {SKINS[1], Color::hex(0xD96A5BFF), Color::hex(0x55585FFF),
      Color::hex(0x2B2320FF), HAIRS[2], "hair_short", "hat_chef",
      "person_apron", Color::hex(0xF7F5F0FF)}},
};

PersonLook find_person_look(const char *id, unsigned seed)
{
    for (const KnownPerson &person : KNOWN_PEOPLE)
    {
        if (strcmp(person.id, id) == 0)
        {
            return person.look;
        }
    }

    for (const char *c = id; *c; c++)
    {
        seed = seed * 31 + (unsigned char)*c;
    }

    // Each call gives a new number from the seed.
    auto pick = [&](size_t count) {
        seed = seed * 1664525u + 1013904223u;
        return (size_t)(seed >> 16) % count;
    };
#define PICK(array) array[pick(sizeof(array) / sizeof(array[0]))]
    PersonLook look = {};
    look.skin = PICK(SKINS);
    look.hair = PICK(HAIRS);
    look.shirt = PICK(SHIRTS);
    look.trousers = PICK(TROUSERS);
    look.hair_model = PICK(HAIR_MODELS);
#undef PICK
    look.shoes = Color::hex(0x4A3428FF);
    look.head_extra = pick(4) == 0 ? "glasses" : nullptr;
    return look;
}

GeneratedObject genmesh_generate_person(const PersonLook &look,
                                        CharacterPose pose)
{
    GeneratedObject person = {};
    // The size of the shoe in the model person_shoe
    float ground = character_ground_offset(0.6f, 0.17f, 0.25f, pose.swing);

    for (float side : {-1.0f, 1.0f})
    {
        // Each arm swings against the leg on its side.
        Vector3 hip = {0.16f * side, 0.6f + ground, 0};
        float leg = pose.swing * side;
        person.push_model("person_leg", hip, look.trousers);
        person.swing_last(hip, leg);
        person.push_model("person_shoe", hip, look.shoes);
        person.swing_last(hip, leg);

        Vector3 shoulder = {0.42f * side, 1.29f + ground, 0};
        float arm = lerp(-pose.swing * side, 2.6f, pose.lift);
        person.push_model("person_sleeve", shoulder, look.shirt);
        person.swing_last(shoulder, arm);
        person.push_model("person_hand", shoulder, look.skin);
        person.swing_last(shoulder, arm);
    }

    Vector3 body = {0, ground, 0};
    Vector3 head = {0, 1.42f + ground, 0};
    person.push_model("person_torso", body, look.shirt);
    person.push_model("person_head", head, look.skin);
    person.push_model("person_face", head);
    person.push_model(look.hair_model, head, look.hair);
    if (look.head_extra)
    {
        person.push_model(look.head_extra, head);
    }
    if (look.body_extra)
    {
        bool colored = look.body_extra_color.a != 0;
        person.push_model(look.body_extra, body,
                          colored ? look.body_extra_color
                                  : Color::hex(0xFFFFFFFF));
    }

    return person;
}
