#include "animal.hpp"

GeneratedObject genmesh_generate_animal(CharacterPose pose)
{
    GeneratedObject animal = {};
    // Legs this short would look odd with a person's wide steps.
    float swing = pose.swing * 0.8f;
    // The size of the hoof in the model sheep_leg
    float ground = character_ground_offset(0.4f, 0.07f, 0.09f, swing);

    // The legs across from each other move together.
    for (float x : {-1.0f, 1.0f})
    {
        for (float z : {-1.0f, 1.0f})
        {
            Vector3 hip = {0.17f * x, 0.4f + ground, 0.27f * z};
            animal.push_model("sheep_leg", hip);
            animal.swing_last(hip, swing * x * z);
        }
    }

    animal.push_model("sheep_body", {0, ground, 0});
    animal.push_model("sheep_head", {0, ground, 0});

    return animal;
}
