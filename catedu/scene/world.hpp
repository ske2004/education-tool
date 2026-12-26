#pragma once
#include "catedu/core/alloc/free_list.hpp"
#include "catedu/genobj/character.hpp"
#include "catedu/scene/space.hpp"
#include "catedu/scene/inventory.hpp"
#include "catedu/scene/plant_growth.hpp"
#include "script.hpp"

// The `look` of an object that is placed here
unsigned object_look(float x, float y);

struct Place;

struct Object
{
    enum class Type : int
    {
        building,
        road,
        player,
        wall,
        tree,
        npc,
        item,
        animal,
        water,
        high_grass,
        prop,
        bridge,
        castle
    } type;

    int floors;
    float x, y, z;
    Place *place;
    char id[32];
    // How far a globe is turned, in degrees. It isn't saved.
    float spin;
    // What the player grows in a garden bed. It isn't saved.
    PlantGrowth growth;
    // How a character is moving. It isn't saved.
    CharacterMotion motion;
    // Picks what a person without a known name looks like. It comes from where
    // they were placed, so it stays the same when the world is loaded again.
    unsigned look;
};

// The object type's name in exported files.
const char *object_type_name(Object::Type type);
// Finds the object type with the name `object_type_name` gives it.
bool object_type_from_name(const char *name, Object::Type *type);

struct Place
{
    bool interior;
    Space space;
    FreeList<Object> objects;

    static Place create();
    void destroy();
    Place clone();

    Object *place_object(Object object);
    void remove_object(int x, int y);
    void remove_object(int x, int y, Object::Type type);
    Object *get_object_at(int x, int y);
    Object *get_object_at(int x, int y, Object::Type type);
    RectI object_bounds(Object &object);

    bool can_place_building(int floors, int x, int y);
    bool can_place_objtype(Object::Type type, int x, int y);
};

struct World
{
    FreeList<Place> places;
    Script *script;
    Place *first;
    Place *current;

    Inventory player_inventory;
    float time_of_day;

    static World create();
    void destroy();
    World clone();
};
