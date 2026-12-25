#include "catedu/gui/editor/camera.hpp"
#include "catedu/gui/transition/transition.hpp"
#include "catedu/scene/physics.hpp"
#include "catedu/scene/world.hpp"
#include "catedu/scene/inventory.hpp"
#include "catedu/ui/user.hpp"
#include <catedu/sys/input.hpp>

enum class NpcState {
    wandering,
    going_to_work,
    working
};

struct PlaytestNpc
{
    TableId body;
    Vector2 movement;
    float timer;
    Object *obj;
    
    Vector2i path[32];
    int path_count;
    int path_index;
    
    NpcState state;
};

struct Playtest
{
    TableId player;
    float player_vz;
    Table<PlaytestNpc> npcs;
    PhysicsWorld physics;
    World world;
    Place *switch_target;
    ScriptNode *current;
    ScriptNode *pending;
    ScriptNode interaction_node;

    // Simulation steps that are due, including a fraction. Starting halfway
    // keeps a 60 FPS screen at one step per frame when frame times wobble.
    float due_steps = 0.5f;
    // Key presses waiting for the next step, some frames don't have any.
    bool enter_pending = false;
    bool jump_pending = false;

    static Playtest create(World world);
    void destroy();

    void update(UiPass &user, Input &input, EditorCamera &camera,
                GuiTransition &transition);

    // Advances the clock by the frame's duration, and returns how many
    // simulation steps to run in the frame.
    int advance_clock(double frame_duration);
    // Moves the player and the NPCs by a number of steps. Stops early when a
    // dialogue starts.
    void simulate(Input &input, GuiTransition &transition, int steps);
    void step(Input &input, GuiTransition &transition);
};
