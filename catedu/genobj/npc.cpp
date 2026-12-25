#include "npc.hpp"

GeneratedObject genmesh_generate_npc(CharacterPose pose)
{
    return genmesh_generate_person(Color::hex(0xff9800FF),
                                   Color::hex(0x424242FF), pose);
}
