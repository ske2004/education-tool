#include "player.hpp"

GeneratedObject genmesh_generate_player(CharacterPose pose)
{
    // The backpack makes the player easy to spot from behind.
    static const PersonLook LOOK = {
        Color::hex(0xF7CBA6FF), Color::hex(0x19B5D8FF), Color::hex(0x2C3E8CFF),
        Color::hex(0xE9E9EEFF), Color::hex(0x6B4226FF), "hair_short",
        nullptr,                "person_backpack",      Color::hex(0xE84C3DFF)};
    return genmesh_generate_person(LOOK, pose);
}
