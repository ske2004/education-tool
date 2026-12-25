#include "player.hpp"

GeneratedObject genmesh_generate_player(CharacterPose pose)
{
    return genmesh_generate_person(Color::hex(0x00bcd4FF),
                                   Color::hex(0x1a237eFF), pose);
}
