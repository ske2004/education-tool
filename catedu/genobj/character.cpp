#include "character.hpp"
#include <string.h>

#define MAX_SWING_DEG 45.0f
// Tiles walked in a cycle of two footsteps
#define CYCLE_LENGTH 1.6f
// The player runs so fast that their legs would be a blur without a limit.
#define MAX_STRIDE_PER_STEP 0.33f
// Moving this far in a step is running.
#define RUN_DISTANCE 0.12f
// 120 beats per minute, with 60 steps per second
#define BEATS_PER_STEP (1.0f / 30.0f)
// The dance repeats after this many beats. It has to be even, because every
// other beat goes to the other side.
#define DANCE_BEATS 8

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

    // The dance freezes while it fades out, and the next one starts over.
    dance += ((dancing ? 1.0f : 0.0f) - dance) * 0.15f;
    if (dancing)
    {
        beat = fmodf(beat + BEATS_PER_STEP, DANCE_BEATS);
    }
    else if (dance < 0.01f)
    {
        dance = beat = 0;
    }
}

CharacterPose CharacterPose::create(const CharacterMotion &motion, float height)
{
    if (motion.riding)
    {
        return {0, 0, 0, 0, true, motion.height_above};
    }
    float lift = clamp(height / 0.5f, 0.0f, 1.0f);
    float swing =
        sinf(motion.stride) * motion.walk * MAX_SWING_DEG * MATH_DEG_TO_RAD;
    return {lerp(swing, 0.45f, lift), lift, motion.dance, motion.beat};
}

float character_ground_offset(float leg_length, float heel, float toe,
                              float swing)
{
    // One foot points up with its heel down, and the other the opposite, so the
    // longer end is the lowest point.
    return leg_length * (cosf(swing) - 1) +
           max(heel, toe) * fabsf(sinf(swing));
}

// Goes smoothly from 0 at `from` to 1 at `to`.
static float ease(float from, float to, float value)
{
    float t = clamp((value - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

Matrix4 character_matrix(const CharacterMotion &motion)
{
    // The dance ends with a spin. When it's cut short, the body turns back the
    // shorter way.
    float spin = 360.0f * ease(6, DANCE_BEATS, motion.beat);
    float yaw = motion.facing + remainderf(spin, 360.0f) * motion.dance;
    return Matrix4::rotate_y(-yaw * MATH_DEG_TO_RAD);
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
    {"Priest",
     {SKINS[1], Color::hex(0x2B2B33FF), Color::hex(0x2B2B33FF),
      Color::hex(0x1F1F24FF), HAIRS[1], "hair_short", "glasses",
      "person_robe", Color::hex(0x2B2B33FF)}},
    {"Abbot",
     {SKINS[0], Color::hex(0x7A5236FF), Color::hex(0x5A3A26FF),
      Color::hex(0x4A3222FF), HAIRS[5], "hair_curly", nullptr,
      "person_robe", Color::hex(0x7A5236FF)}},
    {"Gardener",
     {SKINS[3], Color::hex(0xE8B04AFF), Color::hex(0x4A6FA5FF),
      Color::hex(0x5A7A3CFF), HAIRS[2], "hair_long", "hat_straw",
      "person_apron", Color::hex(0x3F7F4AFF)}},
    {"Headmistress",
     {SKINS[1], Color::hex(0x5B3E9EFF), Color::hex(0x3A2C66FF),
      Color::hex(0x2B2320FF), HAIRS[5], "hair_long", "hat_wizard",
      "person_robe", Color::hex(0x5B3E9EFF)}},
    {"Potion Master",
     {SKINS[3], Color::hex(0x2F7F5CFF), Color::hex(0x24523EFF),
      Color::hex(0x1F1F24FF), HAIRS[0], "hair_curly", "hat_wizard",
      "person_robe", Color::hex(0x2F7F5CFF)}},
    {"Clockmaker",
     {SKINS[0], Color::hex(0xE9DDC2FF), Color::hex(0x5A4030FF),
      Color::hex(0x2B2320FF), HAIRS[5], "hair_short", "glasses",
      "person_apron", Color::hex(0x6B4A2EFF)}},
    // Apprentices of the school of magic
    {"Eliška",
     {SKINS[0], Color::hex(0x35345CFF), Color::hex(0x35345CFF),
      Color::hex(0x2B2320FF), HAIRS[4], "hair_long", "hat_wizard",
      "person_robe", Color::hex(0x35345CFF)}},
    {"Vojta",
     {SKINS[2], Color::hex(0x35345CFF), Color::hex(0x35345CFF),
      Color::hex(0x2B2320FF), HAIRS[1], "hair_short", "glasses",
      "person_robe", Color::hex(0x35345CFF)}},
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

#define LEG_LENGTH 0.6f

// Angles of a limb in radians, see `GeneratedObjectComponent`
struct Limb
{
    float swing, tilt;

    Limb mix(Limb other, float amount) const
    {
        return {lerp(swing, other.swing, amount),
                lerp(tilt, other.tilt, amount)};
    }
};

// The first limb of each pair is on the -X side.
struct Limbs
{
    Limb legs[2], arms[2];
    // How far the hips are to the +X side and above where the legs put them
    float hips, hop;
    // The tilt of everything above the hips
    float lean;
};

// Four beats of pointing up to one side and the other, then two of kicking to
// the sides, and two of spinning with the arms up.
static Limbs find_dance_limbs(float beat)
{
    // Goes to the +X side, back, to the -X side and back in two beats.
    float sway = sinf(beat * MATH_PI);
    float kicking = ease(3.5f, 4.5f, beat) - ease(5.5f, 6.5f, beat);
    float spinning = ease(5.5f, 6.5f, beat) - ease(7.25f, DANCE_BEATS, beat);

    Limbs limbs = {};
    limbs.hips = 0.08f * sway * (1 - kicking) * (1 - spinning);
    limbs.hop = 0.07f * fabsf(sway);
    limbs.lean = lerp(-0.12f, 0.16f, kicking) * sway * (1 - spinning);

    for (int i = 0; i < 2; i++)
    {
        float side = i == 0 ? -1.0f : 1.0f;
        float toward = sway * side;

        // The feet stay where they are while the hips sway.
        float step = atanf((0.05f * side - limbs.hips) / LEG_LENGTH);
        float kick = 0.6f * max(toward, 0.0f) * side;
        limbs.legs[i].tilt = lerp(step, kick, kicking);

        Limb point = {-0.25f * toward, 1.4f + 1.05f * toward};
        Limb balance = {0, 1.35f - 0.35f * toward};
        Limb up = {0, 2.6f};
        limbs.arms[i] = point.mix(balance, kicking).mix(up, spinning);
        limbs.arms[i].tilt *= side;
    }
    return limbs;
}

// How far below the hip the lowest point of a leg's shoe is. The numbers are
// the size of the model person_shoe.
static float leg_reach(Limb leg)
{
    float end = leg.swing > 0 ? 0.17f : 0.25f;
    float reach = LEG_LENGTH * cosf(leg.swing) + end * fabsf(sinf(leg.swing));
    return reach * cosf(leg.tilt) + 0.145f * fabsf(sinf(leg.tilt));
}

GeneratedObject genmesh_generate_person(const PersonLook &look,
                                        CharacterPose pose)
{
    Limbs limbs = find_dance_limbs(pose.beat);
    float dance = pose.dance * (1 - pose.lift);
    for (int i = 0; i < 2; i++)
    {
        // Each arm swings against the leg on its side.
        float side = i == 0 ? -1.0f : 1.0f;
        Limb leg = {pose.swing * side, 0};
        Limb arm = {lerp(-pose.swing * side, 2.6f, pose.lift), 0};
        limbs.legs[i] = leg.mix(limbs.legs[i], dance);
        limbs.arms[i] = arm.mix(limbs.arms[i], dance);
        if (pose.riding)
        {
            limbs.legs[i] = {0.55f, 0.16f * side};
            limbs.arms[i] = {0.6f, -0.3f * side};
        }
    }

    float reach = max(leg_reach(limbs.legs[0]), leg_reach(limbs.legs[1]));
    Vector3 hips = {limbs.hips * dance, reach + limbs.hop * dance, 0};
    float lean = limbs.lean * dance;
    // Where a point above the hips goes when the body leans
    auto above_hips = [&](float x, float y) {
        return hips + Vector3{x * cosf(lean) - y * sinf(lean),
                              x * sinf(lean) + y * cosf(lean), 0};
    };

    GeneratedObject person = {};
    auto push_limb = [&](const char *model, Vector3 joint, Color color,
                         Limb limb) {
        person.push_model(model, joint, color);
        person.swing_last(joint, limb.swing);
        person.tilt_last(joint, limb.tilt);
    };
    for (int i = 0; i < 2; i++)
    {
        float side = i == 0 ? -1.0f : 1.0f;
        Vector3 hip = hips + Vector3{0.16f * side, 0, 0};
        push_limb("person_leg", hip, look.trousers, limbs.legs[i]);
        push_limb("person_shoe", hip, look.shoes, limbs.legs[i]);

        Vector3 shoulder = above_hips(0.42f * side, 1.29f - LEG_LENGTH);
        push_limb("person_sleeve", shoulder, look.shirt, limbs.arms[i]);
        push_limb("person_hand", shoulder, look.skin, limbs.arms[i]);
    }

    auto push_upper = [&](const char *model, Vector3 position, Color color) {
        person.push_model(model, position, color);
        person.tilt_last(position, lean);
    };
    const Color plain = Color::hex(0xFFFFFFFF);
    // The models of the body start at the ground, and those of the head at the
    // neck.
    Vector3 body = above_hips(0, -LEG_LENGTH);
    Vector3 head = above_hips(0, 1.42f - LEG_LENGTH);
    push_upper("person_torso", body, look.shirt);
    push_upper("person_head", head, look.skin);
    push_upper("person_face", head, plain);
    push_upper(look.hair_model, head, look.hair);
    if (look.head_extra)
    {
        push_upper(look.head_extra, head, plain);
    }
    if (pose.riding)
    {
        person.push_model("person_broom", hips);
        person.push_model("flight_shadow", {0, 0.05f - pose.height_above, 0},
                          Color::hex(0x2C3A14FF));
    }
    if (look.body_extra)
    {
        bool colored = look.body_extra_color.a != 0;
        push_upper(look.body_extra, body,
                   colored ? look.body_extra_color : plain);
    }

    return person;
}
