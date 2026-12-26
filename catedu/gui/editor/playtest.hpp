#include "catedu/genobj/globe.hpp"
#include "catedu/gui/editor/camera.hpp"
#include "catedu/gui/transition/transition.hpp"
#include "catedu/scene/physics.hpp"
#include "catedu/scene/world.hpp"
#include "catedu/scene/balance_puzzle.hpp"
#include "catedu/scene/inventory.hpp"
#include "catedu/scene/math_lesson.hpp"
#include "catedu/scene/molecule_puzzle.hpp"
#include "catedu/scene/pea_puzzle.hpp"
#include "catedu/scene/potion_puzzle.hpp"
#include "catedu/ui/user.hpp"
#include <catedu/sys/input.hpp>
#include <set>
#include <utility>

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
    // How long it has been walking to the next point of the path, in seconds.
    float walking_time;
    
    NpcState state;
};

// The player looking at a globe from up close
struct GlobeCloseup
{
    // Null when the player isn't looking at one.
    Object *globe;
    // The continent that the globe spins to or has landed on, -1 for none.
    int continent;
    bool spinning;
    // Whether the player let the globe pick the continent.
    bool surprise;
    GlobeSpin spin;
    // A bit for each continent the globe has landed on.
    unsigned visited;
};

// The player having a math lesson at a blackboard
struct BoardCloseup
{
    // Null when the player isn't at one.
    Object *board;
    MathLesson lesson;
};

// The player solving puzzles at a balance, a molecule board, pea plants or a
// cauldron
struct PuzzleCloseup
{
    // Null when the player isn't at one.
    Object *object;
    // Only the one that belongs to the object is used.
    BalancePuzzle balance;
    MoleculePuzzle molecules;
    PeaPuzzle peas;
    PotionPuzzle potion;

    // Whether the player is at a prop with this ID
    bool at(const char *id) const;
};

// The player taking care of a garden bed
struct GardenCloseup
{
    // Null when the player isn't at one.
    Object *bed;
    // Hours that the player skips, and are still left
    float waiting;
};

// What the player learns from looking at a prop, or null when that's nothing
const char *prop_fact(const char *id);
// What somebody with a known name says, or null
const char *npc_line(const char *id);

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
    bool dance_pending = false;
    // Whether the player already has the marble that the clock dropped today.
    bool marble_caught = false;
    // Whether the player rides the broom, and whether they are about to get off
    bool flying = false;
    bool landing = false;

    GlobeCloseup closeup = {};
    BoardCloseup board_closeup = {};
    PuzzleCloseup puzzle_closeup = {};
    GardenCloseup garden_closeup = {};

    // Whole coordinates where a character would be inside something solid.
    std::set<std::pair<int, int>> blocked;

    static Playtest create(World world);
    void destroy();

    void update(UiPass &user, Input &input, EditorCamera &camera,
                GuiTransition &transition);

    // Advances the clock by the frame's duration, and returns how many
    // simulation steps to run in the frame.
    int advance_clock(double frame_duration);
    // Moves the time of the day, and everything that grows.
    void advance_time(float hours);
    // Moves the player and the NPCs by a number of steps. Stops early when a
    // dialogue starts.
    void simulate(Input &input, GuiTransition &transition, int steps);
    void step(Input &input, GuiTransition &transition);

    // Moves the bodies of the characters by one step.
    void animate_characters();

    void find_blocked_points();
    bool can_stand(Vector2i point);

    // The name of the building that the player is in
    const char *location_name();
    // Gives the player the marble if this is a clock that drops one right now.
    bool catches_marble(const Object *clock);
    void wear_wizard_hat();
    // Gets the player on the broom, which leaves the ground.
    void take_off(Object *broom);
    // Whether there's room to stand right below the player.
    bool can_land();
    // Moves the player in the air by one step. `rise` is 1 to go up and -1 to
    // go down.
    void fly(Vector2 movement, float rise);
    // The player's own object in this place
    Object *player_object();

    // The closest object the player can use with E, or null.
    Object *find_interactable();

    // The object the player looks at from up close, or null.
    Object *closeup_object() const;

    void look_at_board(Object *board);
    void show_board(UiPass &user, Input &input, EditorCamera &camera);
    void look_at_puzzle(Object *object);
    void advance_puzzle(int steps);
    void show_balance(UiPass &user, Input &input, EditorCamera &camera);
    void show_molecules(UiPass &user, Input &input, EditorCamera &camera);
    void show_peas(UiPass &user, Input &input, EditorCamera &camera);
    // Goes on to the next potion, and gives the player one after the last.
    void next_potion();
    void show_potion(UiPass &user, Input &input, EditorCamera &camera);
    void look_at_bed(Object *bed);
    // Skips a part of the hours that the player waits for.
    void advance_waiting(int steps);
    // Puts what has grown into the inventory.
    void harvest(Object *bed);
    void show_bed(UiPass &user, Input &input, EditorCamera &camera);
    // Makes the parts that a lesson or a puzzle puts on the closeup object.
    // Returns false when it keeps its idle part.
    bool closeup_parts(GeneratedObject &parts) const;

    void look_at_globe(Object *globe);
    // Spins the globe that the player looks at. It lands on a continent they
    // haven't seen yet when `continent` is -1.
    void spin_globe(int continent = -1);
    void advance_globe(int steps);
    void show_globe(UiPass &user, Input &input, EditorCamera &camera);
};
