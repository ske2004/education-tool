#pragma once
#include "character.hpp"

// The ID of a player who wears a wizard hat
#define WIZARD_ID "wizard"

GeneratedObject genmesh_generate_player(CharacterPose pose = {},
                                        const char *id = "");
