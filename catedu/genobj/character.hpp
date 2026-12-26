#pragma once
#include "generator.hpp"

// How a character moves its body. All zeros is standing still, facing +Z.
struct CharacterMotion
{
    // How far it moved in this step, set before `advance`.
    Vector2 moved;
    // The direction it turns to and the one it faces now, in degrees.
    float heading, facing;
    // Where the legs are in their swing, in radians.
    float stride;
    // How wide the legs swing: 0 when standing and 1 when running.
    float walk;
    // Whether it dances, how much of the dance shows, from 0 to 1, and how many
    // beats into the dance it is.
    bool dancing;
    float dance, beat;
    // Whether it sits on a broom, and how far below it the ground or a roof is
    bool riding;
    float height_above;

    void face(Vector2 direction);
    // Moves the body by one simulation step.
    void advance();
};

// A character's limbs at one moment
struct CharacterPose
{
    // How far the legs swing, in radians. One goes forward, the other back.
    float swing;
    // How far the arms are lifted in a jump, from 0 to 1.
    float lift;
    // How much of the dance shows, from 0 to 1, and the beat it's at.
    float dance, beat;
    // Whether it sits on a broom, and how far below that its shadow goes
    bool riding;
    float height_above;

    static CharacterPose create(const CharacterMotion &motion, float height);
};

// How high to put a body so that its swinging legs still touch the ground.
// `heel` and `toe` are how far the foot reaches back and forward from the leg.
float character_ground_offset(float leg_length, float heel, float toe,
                              float swing);

// Turns a model from facing +Z to the direction, and further in a dance spin.
Matrix4 character_matrix(const CharacterMotion &motion);

struct PersonLook
{
    Color skin, shirt, trousers, shoes, hair;
    // The model of the hair
    const char *hair_model;
    // Models of a hat or glasses, and of something worn on the body, or null.
    const char *head_extra, *body_extra;
    Color body_extra_color;
};

// People with a known name look like their job, others get a look by chance
// from their name and `seed`.
PersonLook find_person_look(const char *id, unsigned seed);

GeneratedObject genmesh_generate_person(const PersonLook &look,
                                        CharacterPose pose);
