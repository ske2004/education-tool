#include "animal.hpp"
#include "construct.hpp"

GeneratedObject genmesh_generate_animal(CharacterPose pose)
{
    GeneratedObject animal = {};
    // Legs this short would look odd with a person's wide steps.
    float swing = pose.swing * 0.8f;
    float ground = character_ground_offset(0.4f, 0.2f, swing);

    auto part = [&](Vector3 size, Vector3 at, Color color) {
        at.y += ground;
        animal.push_colored_box(
            box3_translate(construct_box(Baseline::Bottom, size), at), color,
            true);
    };

    // Legs (White/Grey), the ones across from each other move together
    for (float x : {-1.0f, 1.0f})
    {
        for (float z : {-1.0f, 1.0f})
        {
            part({0.2f, 0.4f, 0.2f}, {0.2f * x, 0, 0.3f * z},
                 Color::hex(0xEEEEEEFF));
            animal.swing_last({0, 0.4f + ground, 0.3f * z}, swing * x * z);
        }
    }

    // Torso/Body (White Sheep/Cow/Dog)
    part({0.7f, 0.6f, 1.0f}, {0, 0.4f, 0}, Color::hex(0xFFFFFFFF));

    // Head (Pinkish nose or dark)
    part({0.4f, 0.4f, 0.4f}, {0, 0.6f, 0.6f}, Color::hex(0xDDDDDDFF));

    return animal;
}
