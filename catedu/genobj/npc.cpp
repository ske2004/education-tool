#include "npc.hpp"

GeneratedObject genmesh_generate_npc(CharacterPose pose, const char *id,
                                     unsigned look)
{
    return genmesh_generate_person(find_person_look(id, look), pose);
}
