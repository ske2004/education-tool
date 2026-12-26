#pragma once
#include "catedu/genobj/render.hpp"
#include "catedu/genobj/wall.hpp"
#include "world.hpp"

// The tiles that the walls of a place go around, walls included. Empty when
// it's outdoors.
struct Room
{
    RectI area;
    // Whether to cut off the walls that the camera looks over
    bool cutaway;

    static Room find(const Place &place, bool cutaway = false);
    bool indoors() const;
    WallLook wall_look(const Object &wall) const;
};

// Where to put furniture that leans on the south wall, clear of the curtains
#define ROOM_WALL_SIDE -10.6f

// Puts walls around an empty interior. Taller buildings have bigger rooms.
void build_room(Place *place, int floors);
// The Y coordinate halfway between the south and the north wall.
int room_middle(int floors);
// Puts the player and some furniture in a room that `build_room` made. The ID
// is that of the building, since a church needs something else than a house.
void furnish_room(Place *place, int floors, const char *id = "");

// Emits the floor of a room, the way out, and windows in the wall next to it.
void emit_room(GenSink sink, const GenResources &resources,
               const Place &place);
