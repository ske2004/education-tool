#include "player.hpp"
#include <string.h>

GeneratedObject genmesh_generate_player(CharacterPose pose, const char *id)
{
    // The backpack makes the player easy to spot from behind.
    static const PersonLook LOOK = {
        Color::hex(0xF7CBA6FF), Color::hex(0x19B5D8FF), Color::hex(0x2C3E8CFF),
        Color::hex(0xE9E9EEFF), Color::hex(0x6B4226FF), "hair_short",
        nullptr,                "person_backpack",      Color::hex(0xE84C3DFF)};
    PersonLook look = LOOK;
    if (strcmp(id, WIZARD_ID) == 0)
    {
        look.head_extra = "hat_wizard";
    }
    return genmesh_generate_person(look, pose);
}
