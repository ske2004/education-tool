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

    static CharacterPose create(const CharacterMotion &motion, float height);
};

// How high to put a body so that its swinging legs still touch the ground.
float character_ground_offset(float leg_length, float leg_width, float swing);

// Turns a model from facing +Z to the direction.
Matrix4 character_matrix(const CharacterMotion &motion);

GeneratedObject genmesh_generate_person(Color shirt, Color trousers,
                                        CharacterPose pose);
