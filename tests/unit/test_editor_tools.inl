#include "catedu/genobj/building.hpp"
#include "catedu/genobj/animal.hpp"
#include "catedu/genobj/npc.hpp"
#include "catedu/gui/editor/edit_basic.hpp"
#include "catedu/gui/editor/edit_building.hpp"
#include "catedu/gui/editor/edit_delete.hpp"
#include "catedu/gui/editor/edit_line.hpp"
#include "catedu/gui/editor/playtest.hpp"
#include "catedu/resources/resources.hpp"
#include "catedu/scene/render_world.hpp"
#include "catedu/sys/json_fields.hpp"
#include "catedu/scene/navigation.hpp"
#include "catedu/scene/flight.hpp"
#include "catedu/genobj/tree.hpp"
#include <algorithm>
#include <string>
#include "catedu/genobj/balance.hpp"
#include "catedu/genobj/chalk.hpp"
#include "catedu/genobj/molecules.hpp"
#include "catedu/genobj/peas.hpp"
#include "catedu/genobj/player.hpp"
#include "catedu/genobj/potion.hpp"
#include "catedu/genobj/growth.hpp"
#include "catedu/genobj/prop.hpp"
#include "catedu/genobj/render.hpp"
#include "catedu/resources/resources.hpp"
#include "catedu/scene/sample_world.hpp"
#include "tau/tau.h"

// Helper: create a test dispatcher (no file I/O or rendering needed)
static Dispatcher make_test_dispatcher()
{
    return Dispatcher::create();
}

// Helper: create a camera looking straight down at the origin
static Camera make_test_camera()
{
    Camera cam = Camera::init(60);
    cam.set_aspect(1.0f);
    cam.move(0, 0, -20);
    cam.rotate_around({0, 0, 0}, 0, 90);
    return cam;
}

static const Vector2 TEST_VIEWPORT = {800, 600};

// Helper: create input with mouse at screen center (maps to world origin)
static Input make_test_input()
{
    Input input = {};
    input.mouse_pos = {TEST_VIEWPORT.x / 2, TEST_VIEWPORT.y / 2};
    return input;
}

// Helper: create input with left mouse button pressed
static Input make_test_input_click()
{
    Input input = make_test_input();
    input.k[INPUT_MB_LEFT].pressed = true;
    input.k[INPUT_MB_LEFT].held = true;
    return input;
}

// Helper: create input with left mouse button held (not pressed this frame)
static Input make_test_input_held()
{
    Input input = make_test_input();
    input.k[INPUT_MB_LEFT].held = true;
    return input;
}

// Helper: create input with left mouse button released
static Input make_test_input_released()
{
    Input input = make_test_input();
    input.k[INPUT_MB_LEFT].released = true;
    return input;
}

// ============================================================================
// EditBasic tests
// ============================================================================

TEST(EditBasic, CursorComputedFromRayCast)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    Input input = make_test_input();
    EditBasic edit = {};

    edit.update(disp, input, cam, TEST_VIEWPORT, Object::Type::player);

    // Cursor should be a finite value (computed from ray cast)
    CHECK_TRUE(edit.cursor.x == floorf(edit.cursor.x));
    CHECK_TRUE(edit.cursor.y == floorf(edit.cursor.y));

    disp.destroy();
}

TEST(EditBasic, ValidWhenPositionEmpty)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    Input input = make_test_input();
    EditBasic edit = {};

    edit.update(disp, input, cam, TEST_VIEWPORT, Object::Type::player);

    CHECK_TRUE(edit.valid);

    disp.destroy();
}

TEST(EditBasic, InvalidAfterPlacement)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBasic edit = {};

    // First click places the object
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::tree);

    // Same position should now be invalid
    Input input = make_test_input();
    edit.update(disp, input, cam, TEST_VIEWPORT, Object::Type::tree);
    CHECK_FALSE(edit.valid);

    disp.destroy();
}

TEST(EditBasic, ClickPlacesObject)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBasic edit = {};

    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::tree);

    // Object should exist at cursor position
    Object *obj = disp.world.current->get_object_at(edit.cursor.x, edit.cursor.y);
    CHECK_TRUE(obj != nullptr);
    CHECK_EQ((int)obj->type, (int)Object::Type::tree);

    disp.destroy();
}

TEST(EditBasic, NoClickNoPlacement)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBasic edit = {};

    Input input = make_test_input();
    edit.update(disp, input, cam, TEST_VIEWPORT, Object::Type::player);

    // No object placed without click
    Object *obj = disp.world.current->get_object_at(edit.cursor.x, edit.cursor.y);
    CHECK_TRUE(obj == nullptr);

    disp.destroy();
}

TEST(EditBasic, TypeForwardedCorrectly)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBasic edit = {};

    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::player);

    Object *obj = disp.world.current->get_object_at(edit.cursor.x, edit.cursor.y);
    CHECK_TRUE(obj != nullptr);
    CHECK_EQ((int)obj->type, (int)Object::Type::player);

    disp.destroy();
}

// ============================================================================
// EditBuilding tests
// ============================================================================

TEST(EditBuilding, CursorFollowsMouseWhenNotPlacing)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    Input input = make_test_input();
    EditBuilding edit = {};

    edit.update(disp, input, cam, TEST_VIEWPORT);

    // x, y should be set from ray cast
    CHECK_TRUE(edit.x == floorf(edit.x));
    CHECK_TRUE(edit.y == floorf(edit.y));
    CHECK_FALSE(edit.placing);

    disp.destroy();
}

TEST(EditBuilding, FloorClampedTo1Through10)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBuilding edit = {};

    // When not placing, floors resets to 1
    Input input = make_test_input();
    edit.update(disp, input, cam, TEST_VIEWPORT);
    CHECK_EQ(edit.floors, 1);

    // Start placing
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT);

    if (edit.placing)
    {
        // Scroll up to increase floors
        Input scroll_up = make_test_input();
        scroll_up.mouse_wheel = 20;
        edit.update(disp, scroll_up, cam, TEST_VIEWPORT);
        CHECK_TRUE(edit.floors <= 10);

        // Scroll down way past minimum
        Input scroll_down = make_test_input();
        scroll_down.mouse_wheel = -20;
        edit.update(disp, scroll_down, cam, TEST_VIEWPORT);
        CHECK_TRUE(edit.floors >= 1);
    }

    disp.destroy();
}

TEST(EditBuilding, ValidWhenEmpty)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    Input input = make_test_input();
    EditBuilding edit = {};

    edit.update(disp, input, cam, TEST_VIEWPORT);

    CHECK_TRUE(edit.valid);

    disp.destroy();
}

TEST(EditBuilding, ClickStartsPlacing)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBuilding edit = {};

    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT);

    CHECK_TRUE(edit.placing);

    disp.destroy();
}

TEST(EditBuilding, SecondClickCommitsBuilding)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBuilding edit = {};

    // First click: start placing
    Input click1 = make_test_input_click();
    edit.update(disp, click1, cam, TEST_VIEWPORT);
    CHECK_TRUE(edit.placing);

    float bx = edit.x;
    float by = edit.y;

    // Second click: commit
    Input click2 = make_test_input_click();
    edit.update(disp, click2, cam, TEST_VIEWPORT);
    CHECK_FALSE(edit.placing);

    // Building should exist
    Object *obj = disp.world.current->get_object_at(bx, by);
    CHECK_TRUE(obj != nullptr);
    CHECK_EQ((int)obj->type, (int)Object::Type::building);

    disp.destroy();
}

TEST(EditBuilding, ClickOnExistingBuildingEntersPlace)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBuilding edit = {};

    // Place a building directly
    Object building = {};
    building.type = Object::Type::building;
    building.floors = 1;
    building.x = edit.x;
    building.y = edit.y;

    // First, get the cursor position
    Input input = make_test_input();
    edit.update(disp, input, cam, TEST_VIEWPORT);

    building.x = edit.x;
    building.y = edit.y;
    disp.place_object(building);

    // Now click on the building
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT);

    // Should have entered the building's place (current changed)
    // Note: placing will be false since can_place_building fails on occupied spot
    CHECK_FALSE(edit.placing);

    disp.destroy();
}

TEST(EditBuilding, MouseWheelConsumedDuringPlacing)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditBuilding edit = {};

    // Start placing
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT);

    if (edit.placing)
    {
        Input scroll = make_test_input();
        scroll.mouse_wheel = 3;
        edit.update(disp, scroll, cam, TEST_VIEWPORT);
        // mouse_wheel should be zeroed (consumed)
        CHECK_EQ(scroll.mouse_wheel, 0);
    }

    disp.destroy();
}

// ============================================================================
// EditDelete tests
// ============================================================================

TEST(EditDelete, NoTargetWhenEmpty)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    Input input = make_test_input();
    EditDelete edit = {};

    edit.update(disp, input, cam, TEST_VIEWPORT);

    CHECK_FALSE(edit.has_target);

    disp.destroy();
}

TEST(EditDelete, HasTargetWhenObjectUnderCursor)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditDelete edit = {};

    // First, get cursor position
    Input input = make_test_input();
    edit.update(disp, input, cam, TEST_VIEWPORT);

    // Place a wall at cursor (wall is 1x1, easy to hit)
    Object wall = {};
    wall.type = Object::Type::wall;
    wall.x = edit.target_bounds.pos.x; // use cursor area
    wall.y = edit.target_bounds.pos.y;

    // Re-approach: place at known position, then check
    // Use EditBasic to get cursor pos first
    EditBasic basic = {};
    basic.update(disp, input, cam, TEST_VIEWPORT, Object::Type::wall);

    wall.x = basic.cursor.x;
    wall.y = basic.cursor.y;
    disp.place_object(wall);

    // Now check delete targeting
    edit.update(disp, input, cam, TEST_VIEWPORT);
    CHECK_TRUE(edit.has_target);

    disp.destroy();
}

TEST(EditDelete, TargetBoundsSetCorrectly)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditDelete edit = {};
    Input input = make_test_input();

    // Get cursor position
    EditBasic basic = {};
    basic.update(disp, input, cam, TEST_VIEWPORT, Object::Type::wall);

    // Place wall at cursor
    Object wall = {};
    wall.type = Object::Type::wall;
    wall.x = basic.cursor.x;
    wall.y = basic.cursor.y;
    disp.place_object(wall);

    edit.update(disp, input, cam, TEST_VIEWPORT);

    CHECK_TRUE(edit.has_target);
    // Wall is 1x1, bounds should have size 1x1
    CHECK_EQ(edit.target_bounds.siz.x, 1);
    CHECK_EQ(edit.target_bounds.siz.y, 1);

    disp.destroy();
}

TEST(EditDelete, HeldClickRemovesObject)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditDelete edit = {};
    Input input = make_test_input();

    // Get cursor position
    EditBasic basic = {};
    basic.update(disp, input, cam, TEST_VIEWPORT, Object::Type::wall);

    // Place wall at cursor
    Object wall = {};
    wall.type = Object::Type::wall;
    wall.x = basic.cursor.x;
    wall.y = basic.cursor.y;
    disp.place_object(wall);

    // Held click should remove it
    Input held = make_test_input_held();
    edit.update(disp, held, cam, TEST_VIEWPORT);

    // Object should be gone now
    Input check = make_test_input();
    edit.update(disp, check, cam, TEST_VIEWPORT);
    CHECK_FALSE(edit.has_target);

    disp.destroy();
}

TEST(EditDelete, NoRemovalWithoutClick)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditDelete edit = {};
    Input input = make_test_input();

    // Get cursor position
    EditBasic basic = {};
    basic.update(disp, input, cam, TEST_VIEWPORT, Object::Type::wall);

    // Place wall at cursor
    Object wall = {};
    wall.type = Object::Type::wall;
    wall.x = basic.cursor.x;
    wall.y = basic.cursor.y;
    disp.place_object(wall);

    // Just hover, no click
    edit.update(disp, input, cam, TEST_VIEWPORT);

    // Object should still be there
    CHECK_TRUE(edit.has_target);
    Object *obj = disp.world.current->get_object_at(basic.cursor.x, basic.cursor.y);
    CHECK_TRUE(obj != nullptr);

    disp.destroy();
}

// ============================================================================
// Player placement tests
// ============================================================================

TEST(PlayerPlacement, CanPlaceOnRoad)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::road, 0, 0, 0});
    disp.place_object({Object::Type::player, 0, 0, 0});

    Object *player = disp.world.current->get_object_at(0, 0, Object::Type::player);
    CHECK_TRUE(player != nullptr);
    // Plain lookups still return the road the player stands on
    CHECK_EQ((int)disp.world.current->get_object_at(0, 0)->type,
             (int)Object::Type::road);

    disp.destroy();
}

TEST(PlayerPlacement, CannotPlaceOnWall)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::wall, 0, 0, 0});
    CHECK_FALSE(disp.world.current->can_place_objtype(Object::Type::player, 0, 0));

    disp.destroy();
}

TEST(PlayerPlacement, InvalidPlacementKeepsExistingPlayer)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::player, 0, 10, 10});
    disp.place_object({Object::Type::wall, 0, 0, 0});
    disp.place_object({Object::Type::player, 0, 0, 0});

    CHECK_TRUE(disp.world.current->get_object_at(10, 10, Object::Type::player) != nullptr);

    disp.destroy();
}

TEST(PlayerPlacement, ObjectsCannotBePlacedOnPlayer)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::player, 0, 0, 0});
    CHECK_FALSE(disp.world.current->can_place_objtype(Object::Type::tree, 0, 0));
    CHECK_FALSE(disp.world.current->can_place_building(1, 0, 0));
    CHECK_TRUE(disp.world.current->can_place_objtype(Object::Type::road, 0, 0));

    disp.destroy();
}

TEST(PlayerPlacement, UndoRoadUnderPlayerRemovesRoad)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::player, 0, 0, 0});
    disp.place_object({Object::Type::road, 0, 0, 0});
    disp.undo();

    CHECK_TRUE(disp.world.current->get_object_at(0, 0, Object::Type::road) == nullptr);
    CHECK_TRUE(disp.world.current->get_object_at(0, 0, Object::Type::player) != nullptr);

    disp.destroy();
}

TEST(PlayerPlacement, DeleteTargetsPlayerOnRoad)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditDelete edit = {};
    Input input = make_test_input();

    EditBasic basic = {};
    basic.update(disp, input, cam, TEST_VIEWPORT, Object::Type::road);

    disp.place_object({Object::Type::road, 0, basic.cursor.x, basic.cursor.y});
    disp.place_object({Object::Type::player, 0, basic.cursor.x, basic.cursor.y});

    Input held = make_test_input_held();
    edit.update(disp, held, cam, TEST_VIEWPORT);

    CHECK_TRUE(disp.world.current->get_object_at(basic.cursor.x, basic.cursor.y,
                                                 Object::Type::player) == nullptr);
    CHECK_TRUE(disp.world.current->get_object_at(basic.cursor.x, basic.cursor.y,
                                                 Object::Type::road) != nullptr);

    disp.destroy();
}

// ============================================================================
// EditLine tests
// ============================================================================

TEST(EditLine, CursorUpdatedEachFrame)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    Input input = make_test_input();
    EditLine edit = {};

    edit.update(disp, input, cam, TEST_VIEWPORT, Object::Type::road);

    CHECK_TRUE(edit.cursor.x == floorf(edit.cursor.x));
    CHECK_TRUE(edit.cursor.y == floorf(edit.cursor.y));

    disp.destroy();
}

TEST(EditLine, PressStartsDrag)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditLine edit = {};

    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::road);

    CHECK_TRUE(edit.started);

    disp.destroy();
}

TEST(EditLine, ReleaseCommitsPlacement)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditLine edit = {};

    // Press to start
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::wall);
    CHECK_TRUE(edit.started);

    float sx = edit.pointer_start.x;
    float sy = edit.pointer_start.y;

    // Release to commit (same position = single point)
    Input release = make_test_input_released();
    edit.update(disp, release, cam, TEST_VIEWPORT, Object::Type::wall);

    // Object should be placed at start position
    Object *obj = disp.world.current->get_object_at(sx, sy);
    CHECK_TRUE(obj != nullptr);
    CHECK_EQ((int)obj->type, (int)Object::Type::wall);

    disp.destroy();
}

TEST(EditLine, PointerStartEndTracked)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditLine edit = {};

    // No drag: start and end should match cursor
    Input input = make_test_input();
    edit.update(disp, input, cam, TEST_VIEWPORT, Object::Type::road);

    CHECK_TRUE(edit.pointer_start.x == edit.cursor.x);
    CHECK_TRUE(edit.pointer_start.y == edit.cursor.y);
    CHECK_TRUE(edit.pointer_end.x == edit.cursor.x);
    CHECK_TRUE(edit.pointer_end.y == edit.cursor.y);

    disp.destroy();
}

TEST(EditLine, NoPlacementWithoutRelease)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditLine edit = {};

    // Press to start
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::road);

    float sx = edit.pointer_start.x;
    float sy = edit.pointer_start.y;

    // Hold without release
    Input held = make_test_input_held();
    edit.update(disp, held, cam, TEST_VIEWPORT, Object::Type::road);

    // Nothing placed yet
    Object *obj = disp.world.current->get_object_at(sx, sy);
    CHECK_TRUE(obj == nullptr);

    disp.destroy();
}

TEST(EditLine, WorksWithWallType)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditLine edit = {};

    // Press
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::wall);

    float sx = edit.pointer_start.x;
    float sy = edit.pointer_start.y;

    // Release
    Input release = make_test_input_released();
    edit.update(disp, release, cam, TEST_VIEWPORT, Object::Type::wall);

    Object *obj = disp.world.current->get_object_at(sx, sy);
    CHECK_TRUE(obj != nullptr);
    CHECK_EQ((int)obj->type, (int)Object::Type::wall);

    disp.destroy();
}

TEST(EditLine, WorksWithRoadType)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditLine edit = {};

    // Press
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::road);

    float sx = edit.pointer_start.x;
    float sy = edit.pointer_start.y;

    // Release
    Input release = make_test_input_released();
    edit.update(disp, release, cam, TEST_VIEWPORT, Object::Type::road);

    Object *obj = disp.world.current->get_object_at(sx, sy);
    CHECK_TRUE(obj != nullptr);
    CHECK_EQ((int)obj->type, (int)Object::Type::road);

    disp.destroy();
}

// ============================================================================
// Dispatcher Undo / Redo & Building Lifecycle tests
// ============================================================================

TEST(DispatcherUndoRedo, UndoAndRedoFirstAction)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::tree, 0, 4, 4});
    CHECK_TRUE(disp.world.current->get_object_at(4, 4) != nullptr);

    disp.undo();
    CHECK_TRUE(disp.world.current->get_object_at(4, 4) == nullptr);

    disp.redo();
    CHECK_TRUE(disp.world.current->get_object_at(4, 4) != nullptr);

    disp.destroy();
}

TEST(DispatcherUndoRedo, CrossPlaceUndoRedoIsolation)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::building, 2, 0, 0});
    Object *bldg = disp.world.current->get_object_at(0, 0);
    REQUIRE_TRUE(bldg != nullptr);

    disp.enter_place(bldg);
    Place *interior = disp.world.current;
    REQUIRE_TRUE(interior != disp.world.first);

    disp.place_object({Object::Type::item, 0, 1, -8});
    CHECK_TRUE(interior->get_object_at(1, -8, Object::Type::item) != nullptr);

    // Undo inside interior
    disp.undo();
    CHECK_TRUE(interior->get_object_at(1, -8, Object::Type::item) == nullptr);

    // Switch to outdoor place and attempt redo: should NOT redo interior action outdoors
    disp.world.current = disp.world.first;
    disp.redo();
    CHECK_TRUE(disp.world.first->get_object_at(1, -8, Object::Type::item) == nullptr);

    // Switch back inside and redo: should restore interior item
    disp.world.current = interior;
    disp.redo();
    CHECK_TRUE(interior->get_object_at(1, -8, Object::Type::item) != nullptr);

    disp.destroy();
}

TEST(DispatcherUndoRedo, BuildingRemovalUndoRedoAndCloneSafety)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::building, 2, 0, 0});
    Object *bldg = disp.world.current->get_object_at(0, 0);
    REQUIRE_TRUE(bldg != nullptr);

    disp.enter_place(bldg);
    Place *interior = disp.world.current;
    interior->place_object({Object::Type::item, 0, 1, -8});
    ScriptNode *enter_ev = disp.world.script->acquire_place_event(interior);
    REQUIRE_TRUE(enter_ev != nullptr);

    // Return outdoors and delete the building
    disp.world.current = disp.world.first;
    disp.remove_object(bldg);
    CHECK_TRUE(disp.world.current->get_object_at(0, 0) == nullptr);

    // Cloning the world while a building with a script event is deleted must not assert
    World cloned = disp.world.clone();
    cloned.destroy();

    // Undo deletion: building, its interior item, and script event place pointer are restored
    disp.undo();
    Object *restored = disp.world.current->get_object_at(0, 0);
    REQUIRE_TRUE(restored != nullptr);
    REQUIRE_TRUE(restored->place != nullptr);
    CHECK_TRUE(restored->place->get_object_at(1, -8, Object::Type::item) != nullptr);
    CHECK_EQ(enter_ev->place, restored->place);

    // Redo deletion and undo again
    disp.redo();
    CHECK_TRUE(disp.world.current->get_object_at(0, 0) == nullptr);
    disp.undo();
    restored = disp.world.current->get_object_at(0, 0);
    REQUIRE_TRUE(restored != nullptr);
    REQUIRE_TRUE(restored->place != nullptr);
    CHECK_TRUE(restored->place->get_object_at(1, -8, Object::Type::item) != nullptr);

    disp.destroy();
}

// ============================================================================
// Raycast & Navigation Edge Cases
// ============================================================================

TEST(EditorRaycast, SkywardCameraDoesNotPlaceOrCrash)
{
    Dispatcher disp = make_test_dispatcher();
    // Camera above ground looking straight up (away from y=0 plane)
    Camera cam = Camera::init(60);
    cam.set_aspect(1.0f);
    cam.move(0, 10, 0);

    Input click = make_test_input_click();

    EditBasic basic = {};
    basic.valid = true;
    basic.update(disp, click, cam, TEST_VIEWPORT, Object::Type::tree);
    CHECK_FALSE(basic.valid);

    EditBuilding bldg = {};
    bldg.valid = true;
    bldg.update(disp, click, cam, TEST_VIEWPORT);
    CHECK_FALSE(bldg.valid);
    CHECK_FALSE(bldg.placing);

    EditDelete del = {};
    del.has_target = true;
    del.update(disp, click, cam, TEST_VIEWPORT);
    CHECK_FALSE(del.has_target);

    EditLine line = {};
    line.update(disp, click, cam, TEST_VIEWPORT, Object::Type::road);
    CHECK_FALSE(line.started);

    disp.destroy();
}

TEST(Buildings, EveryLookHasItsModelsAndFits)
{
    for (int floors : {1, 2, 3, 5, 30})
    {
        for (unsigned seed = 0; seed < 20; seed++)
        {
            const char *id =
                seed < BUILDING_ID_COUNT ? BUILDING_IDS[seed] : "";
            GeneratedObject object =
                genmesh_generate_building(floors, id, seed);
            CHECK(object.num_components < COMPONENT_COUNT);
            for (size_t i = 0; i < object.num_components; i++)
            {
                const char *path = nullptr;
                int submodel = 0;
                const char *model = object.components[i].model;
                CHECK(!model || find_model_source(model, &path, &submodel));
            }
        }
    }
}

TEST(Buildings, WindowsLightUpAtNight)
{
    GeneratedObject object = genmesh_generate_building(2, "library");
    int windows = 0;
    for (size_t i = 0; i < object.num_components; i++)
    {
        windows += object.components[i].night_color.a > 0;
    }
    CHECK_EQ(windows, 2);
}

// Counts the props that are at least partly inside a wall. Those that lie flat
// or hang on a wall don't count.
static int props_in_walls(Place &place)
{
    int count = 0;
    for (auto &prop : iter(place.objects))
    {
        const PropModel *model = find_prop_model(prop.id);
        if (prop.type != Object::Type::prop || !model)
        {
            continue;
        }
        Rect area = {Vector2{prop.x, prop.y} + model->footprint.pos,
                     model->footprint.siz};
        for (auto &wall : iter(place.objects))
        {
            if (wall.type == Object::Type::wall &&
                area.siz.x > 0 &&
                rect_vs_rect(area, {wall.x, wall.y, 1, 1}))
            {
                count++;
            }
        }
    }
    return count;
}

TEST(Rooms, FurnitureFitsInRoomsOfEverySize)
{
    for (int i = 0; i < 11 * 11; i++)
    {
        const char *id = i % 11 == 0 ? "" : BUILDING_IDS[i % 11 - 1];
        int floors = i / 11;
        Place place = Place::create();
        place.interior = true;
        build_room(&place, floors);
        furnish_room(&place, floors, id);
        CHECK_EQ(props_in_walls(place), 0);

        int players = 0, props = 0;
        for (auto &object : iter(place.objects))
        {
            players += object.type == Object::Type::player;
            props += object.type == Object::Type::prop;
        }
        CHECK_EQ(players, 1);
        CHECK(props >= 5);
        place.destroy();
    }

    Dispatcher disp = generate_sample_world();
    for (auto &place : iter(disp.world.places))
    {
        CHECK_EQ(props_in_walls(place), 0);
    }
    disp.world.destroy();
}

static Vector2 player_position(Playtest &playtest);

TEST(Buildings, StyleDecidesTheFurniture)
{
    const char *const styles[][2] = {{"church", "altar"},
                                     {"monastery", "pea_plants"},
                                     {"cathedral", "altar"},
                                     {"castle_school", "floating_candles"},
                                     {"old_town_hall", "brno_dragon"},
                                     {"apothecary", "cauldron"}};
    for (auto &style : styles)
    {
        const char *id = style[0];
        Dispatcher disp = make_test_dispatcher();
        Object building = {Object::Type::building, 3, 0, 0};
        strcpy(building.id, id);
        disp.enter_place(disp.world.first->place_object(building));

        const char *expected = style[1];
        bool found = false;
        for (auto &object : iter(disp.world.current->objects))
        {
            found |= strcmp(object.id, expected) == 0;
        }
        CHECK(found);
        disp.destroy();
    }
}

TEST(Rooms, PlayerCanWalkToTheDoor)
{
    Dispatcher disp = generate_sample_world();
    for (auto &object : iter(disp.world.first->objects))
    {
        if (!object.place)
        {
            continue;
        }
        World world = disp.world.clone();
        for (auto &copy : iter(world.first->objects))
        {
            if (copy.x == object.x && copy.y == object.y && copy.place)
            {
                world.first = world.current = copy.place;
                break;
            }
        }
        Playtest playtest = Playtest::create(world);
        Vector2 start = player_position(playtest);
        auto path = find_path(
            [&](Vector2i point) { return playtest.can_stand(point); },
            {(int)roundf(start.x), (int)roundf(start.y)}, {0, -10});
        CHECK_FALSE(path.empty());
        playtest.destroy();
    }
    disp.world.destroy();
}

TEST(Rooms, OnlyTheWallInFrontOfTheCameraIsLow)
{
    Place place = Place::create();
    place.interior = true;
    build_room(&place, 1);
    Object north = {Object::Type::wall, 0, 0, -5};
    Object south = {Object::Type::wall, 0, 0, -12};
    CHECK(Room::find(place, true).wall_look(north) == WallLook::indoor_low);
    CHECK(Room::find(place, true).wall_look(south) == WallLook::indoor);
    // Exports have whole walls.
    CHECK(Room::find(place).wall_look(north) == WallLook::indoor);
    place.interior = false;
    CHECK(Room::find(place, true).wall_look(north) == WallLook::outdoor);
    place.destroy();
}

TEST(Camera, LooksAtAPointFromEverySide)
{
    for (Vector3 to : {Vector3{0, 0, 5}, Vector3{3, -4, 1}, Vector3{-2, 6, -3},
                       Vector3{0, -1, -8}, Vector3{0, -9, 0}})
    {
        Camera camera = Camera::init(60);
        camera.position = {10, 20, 30};
        camera.look_at(camera.position + to);
        CHECK(vector3_dot(camera.ray().direction, vector3_normalize(to)) >
              0.9999f);
    }
}

TEST(JsonFields, ReadsOnlyWholeVectors)
{
    float v[3] = {7, 8, 9};
    CHECK_FALSE(json_match_vector3("{\"pos\": [1, 2]}", "pos", v));
    CHECK_FALSE(json_match_vector3("{\"pos\": [1, 2, 3, 4]}", "pos", v));
    CHECK_FALSE(json_match_vector3("{\"pos\": 1}", "pos", v));
    CHECK(v[0] == 7 && v[1] == 8 && v[2] == 9);
    CHECK(json_match_vector3("{\"pos\": [1.5, -2 , 3e1]}", "pos", v));
    CHECK(v[0] == 1.5f && v[1] == -2 && v[2] == 30);
}

TEST(Navigation, WalkabilityMatchesTheObjectsOnEveryTile)
{
    Dispatcher disp = generate_sample_world();
    Object *tree = nullptr;
    for (auto &object : iter(disp.world.first->objects))
    {
        if (object.type == Object::Type::tree)
        {
            tree = &object;
        }
    }
    CHECK(tree != nullptr);
    Vector2i removed = {(int)tree->x, (int)tree->y};
    CHECK_FALSE(is_walkable(disp.world.first, removed));
    disp.world.first->remove_object(removed.x, removed.y);
    CHECK_TRUE(is_walkable(disp.world.first, removed));

    int blocked = 0;
    for (auto &place : iter(disp.world.places))
    {
        for (int y = -40; y <= 40; y++)
        {
            for (int x = -40; x <= 40; x++)
            {
                Object *object = place.get_object_at(x, y);
                bool blocks = object &&
                              (object->type == Object::Type::building ||
                               object->type == Object::Type::castle ||
                               object->type == Object::Type::wall ||
                               object->type == Object::Type::tree ||
                               object->type == Object::Type::water);
                blocked += blocks;
                CHECK(is_walkable(&place, {x, y}) == !blocks);
            }
        }
    }
    CHECK(blocked > 100);

    disp.destroy();
}

TEST(Navigation, CastleBlocksWalkabilityAndHighBuildingSafe)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::castle, 4, 0, 0});
    CHECK_FALSE(is_walkable(disp.world.current, {0, 0}));
    CHECK_TRUE(is_walkable(disp.world.current, {10, 10}));

    GeneratedObject tall = genmesh_generate_building(30);
    CHECK_TRUE(tall.num_components <= COMPONENT_COUNT);

    disp.destroy();
}

TEST(DispatcherUndoRedo, EditLineDragCompoundUndoRedo)
{
    Dispatcher disp = make_test_dispatcher();
    Camera cam = make_test_camera();
    EditLine edit = {};

    // Start drag
    Input click = make_test_input_click();
    edit.update(disp, click, cam, TEST_VIEWPORT, Object::Type::wall);

    // Set drag range from (0, 0) to (3, 0)
    edit.pointer_start = {0, 0};
    edit.pointer_end = {3, 0};
    edit.started = true;

    // Release to commit the line placement
    Input release = make_test_input_released();
    edit.update(disp, release, cam, TEST_VIEWPORT, Object::Type::wall);

    // Verify all 4 wall tiles are placed
    for (int x = 0; x <= 3; x++)
    {
        Object *obj = disp.world.current->get_object_at(x, 0);
        REQUIRE_TRUE(obj != nullptr);
        CHECK_EQ((int)obj->type, (int)Object::Type::wall);
    }

    // 1 undo removes the entire line
    disp.undo();
    for (int x = 0; x <= 3; x++)
    {
        CHECK_TRUE(disp.world.current->get_object_at(x, 0) == nullptr);
    }

    // 1 redo restores the entire line
    disp.redo();
    for (int x = 0; x <= 3; x++)
    {
        Object *obj = disp.world.current->get_object_at(x, 0);
        REQUIRE_TRUE(obj != nullptr);
        CHECK_EQ((int)obj->type, (int)Object::Type::wall);
    }

    disp.destroy();
}

TEST(DispatcherUndoRedo, PlayerReplacementCompoundUndoRedo)
{
    Dispatcher disp = make_test_dispatcher();

    disp.place_object({Object::Type::player, 0, 0, 0});
    CHECK_TRUE(disp.world.current->get_object_at(0, 0, Object::Type::player) != nullptr);

    // Place a new player at (10, 10). Replaces the old player in a compound group.
    disp.place_object({Object::Type::player, 0, 10, 10});
    CHECK_TRUE(disp.world.current->get_object_at(0, 0, Object::Type::player) == nullptr);
    CHECK_TRUE(disp.world.current->get_object_at(10, 10, Object::Type::player) != nullptr);

    // 1 undo removes the new player AND restores the old player
    disp.undo();
    CHECK_TRUE(disp.world.current->get_object_at(0, 0, Object::Type::player) != nullptr);
    CHECK_TRUE(disp.world.current->get_object_at(10, 10, Object::Type::player) == nullptr);

    // 1 redo removes the old player AND restores the new player
    disp.redo();
    CHECK_TRUE(disp.world.current->get_object_at(0, 0, Object::Type::player) == nullptr);
    CHECK_TRUE(disp.world.current->get_object_at(10, 10, Object::Type::player) != nullptr);

    disp.destroy();
}

TEST(BridgePlacement, BridgeCanBePlacedOverWaterAndWalkable)
{
    Dispatcher disp = make_test_dispatcher();

    // Place water at (5, 5)
    disp.place_object({Object::Type::water, 0, 5, 5});
    Object *water = disp.world.current->get_object_at(5, 5, Object::Type::water);
    REQUIRE_TRUE(water != nullptr);
    // Unbridged water is not walkable
    CHECK_FALSE(is_walkable(disp.world.current, {5, 5}));

    // Can place bridge over water
    CHECK_TRUE(disp.world.current->can_place_objtype(Object::Type::bridge, 5, 5));
    disp.place_object({Object::Type::bridge, 0, 5, 5});
    Object *bridge = disp.world.current->get_object_at(5, 5, Object::Type::bridge);
    REQUIRE_TRUE(bridge != nullptr);

    // get_object_at prefers bridge over water
    Object *top = disp.world.current->get_object_at(5, 5);
    REQUIRE_TRUE(top != nullptr);
    CHECK_EQ((int)top->type, (int)Object::Type::bridge);

    // Bridged water is walkable
    CHECK_TRUE(is_walkable(disp.world.current, {5, 5}));

    // Cannot place a second bridge on the same tile
    CHECK_FALSE(disp.world.current->can_place_objtype(Object::Type::bridge, 5, 5));

    // Remove the bridge: water remains underneath and keeps tile claimed
    disp.remove_object(5, 5);
    CHECK_TRUE(disp.world.current->get_object_at(5, 5, Object::Type::bridge) == nullptr);
    CHECK_TRUE(disp.world.current->get_object_at(5, 5, Object::Type::water) != nullptr);
    CHECK_TRUE(disp.world.current->space.is_region_claimed({5, 5, 1, 1}));
    CHECK_FALSE(is_walkable(disp.world.current, {5, 5}));

    // Cannot place wall on water
    CHECK_FALSE(disp.world.current->can_place_objtype(Object::Type::wall, 5, 5));

    disp.destroy();
}

TEST(Playtest, NoHardcodedItemsAndWaterColliderSkippedWhenBridged)
{
    World world = World::create();
    world.first->place_object({Object::Type::player, 0, 0, 0});
    world.first->place_object({Object::Type::water, 0, 2, 2});
    world.first->place_object({Object::Type::bridge, 0, 2, 2});
    world.first->place_object({Object::Type::water, 0, 6, 6});

    Playtest playtest = Playtest::create(world);

    // Ensure no hardcoded items were generated
    int item_count = 0;
    for (auto &obj : iter(playtest.world.first->objects))
    {
        if (obj.type == Object::Type::item)
        {
            item_count++;
        }
    }
    CHECK_EQ(item_count, 0);

    // Bridged water at (2, 2) has no solid physics collider, open water at (6, 6) does
    bool found_bridged_water = false;
    bool found_open_water = false;
    for (auto [id, body] : iter(playtest.physics.bodies))
    {
        if (body.solid && rect_center(body.area).x == 2 &&
            rect_center(body.area).y == 2)
        {
            found_bridged_water = true;
        }
        if (body.solid && rect_center(body.area).x == 6 &&
            rect_center(body.area).y == 6)
        {
            found_open_water = true;
        }
    }
    CHECK_FALSE(found_bridged_water);
    CHECK_TRUE(found_open_water);

    playtest.destroy();
}

TEST(SampleWorld, PopulatesNamedNpcsItemsPropsAndEducationalScript)
{
    Dispatcher disp = generate_sample_world();
    Place *outdoor = disp.world.first;
    REQUIRE_TRUE(outdoor != nullptr);
    CHECK_EQ(disp.world.current, outdoor);

    int place_count = 0;
    int interior_with_props_count = 0;
    int total_npc_count = 0;
    int named_npc_count = 0;
    int total_item_count = 0;
    int named_item_count = 0;
    int total_prop_count = 0;
    int named_prop_count = 0;
    int desk_count = 0;
    int puzzle_count = 0;

    bool found_mayor = false;
    bool found_engineer = false;
    bool found_botanist = false;
    bool found_librarian = false;
    bool found_headmistress = false;
    bool found_solar_lens = false;
    bool found_ancient_gear = false;

    bool has_road = false;
    bool has_building = false;
    bool has_water = false;
    bool has_tree = false;
    bool has_animal = false;
    bool has_high_grass = false;
    bool has_player = false;
    int outdoor_prop_count = 0;

    for (auto &place : iter(disp.world.places))
    {
        place_count++;
        int place_props = 0;
        bool place_has_player = false;

        for (auto &obj : iter(place.objects))
        {
            if (obj.type == Object::Type::player)
            {
                place_has_player = true;
                if (&place == outdoor)
                    has_player = true;
            }
            else if (obj.type == Object::Type::road)
            {
                has_road = true;
            }
            else if (obj.type == Object::Type::building)
            {
                has_building = true;
                CHECK_TRUE(obj.place != nullptr);
            }
            else if (obj.type == Object::Type::water)
            {
                has_water = true;
            }
            else if (obj.type == Object::Type::tree)
            {
                has_tree = true;
            }
            else if (obj.type == Object::Type::animal)
            {
                has_animal = true;
            }
            else if (obj.type == Object::Type::high_grass)
            {
                has_high_grass = true;
            }
            else if (obj.type == Object::Type::npc)
            {
                total_npc_count++;
                if (obj.id[0] != '\0')
                    named_npc_count++;
                if (strcmp(obj.id, "Mayor") == 0)
                    found_mayor = true;
                if (strcmp(obj.id, "Engineer") == 0)
                    found_engineer = true;
                if (strcmp(obj.id, "Botanist") == 0)
                    found_botanist = true;
                if (strcmp(obj.id, "Librarian") == 0)
                    found_librarian = true;
                if (strcmp(obj.id, "Headmistress") == 0)
                    found_headmistress = true;
            }
            else if (obj.type == Object::Type::item)
            {
                total_item_count++;
                if (obj.id[0] != '\0')
                    named_item_count++;
                if (strcmp(obj.id, "Solar Lens") == 0)
                    found_solar_lens = true;
                if (strcmp(obj.id, "Ancient Gear") == 0)
                    found_ancient_gear = true;
            }
            else if (obj.type == Object::Type::prop)
            {
                total_prop_count++;
                place_props++;
                if (obj.id[0] != '\0')
                    named_prop_count++;
                CHECK_TRUE(find_prop_model(obj.id));
                desk_count += strcmp(obj.id, "desk") == 0;
                puzzle_count += strcmp(obj.id, "balance") == 0 ||
                                strcmp(obj.id, "molecules") == 0;
                if (&place == outdoor)
                    outdoor_prop_count++;
            }
        }

        CHECK_TRUE(place_has_player);
        if (place.interior && place_props > 0)
        {
            interior_with_props_count++;
        }
    }

    // 1 outdoor place + 7 building interiors
    CHECK_EQ(place_count, 8);
    CHECK_EQ(interior_with_props_count, 7);
    CHECK_EQ(desk_count, 4);
    CHECK_EQ(puzzle_count, 2);

    CHECK_TRUE(has_road);
    CHECK_TRUE(has_building);
    CHECK_TRUE(has_water);
    CHECK_TRUE(has_tree);
    CHECK_TRUE(has_animal);
    CHECK_TRUE(has_high_grass);
    CHECK_TRUE(has_player);

    // All NPCs and quest items have non-empty IDs
    CHECK_GE(total_npc_count, 4);
    CHECK_EQ(named_npc_count, total_npc_count);
    CHECK_TRUE(found_mayor);
    CHECK_TRUE(found_engineer);
    CHECK_TRUE(found_botanist);
    CHECK_TRUE(found_librarian);
    CHECK_TRUE(found_headmistress);

    CHECK_GE(total_item_count, 2);
    CHECK_EQ(named_item_count, total_item_count);
    CHECK_TRUE(found_solar_lens);
    CHECK_TRUE(found_ancient_gear);

    CHECK_GT(outdoor_prop_count, 0);
    CHECK_GT(total_prop_count, outdoor_prop_count);
    CHECK_EQ(named_prop_count, total_prop_count);

    // Verify script structure (start event + 4 place events + yes/no branch)
    Script *script = disp.world.script;
    REQUIRE_TRUE(script != nullptr);
    ScriptNode *start_ev = script->get_start_event();
    REQUIRE_TRUE(start_ev != nullptr);
    CHECK_EQ(script->root, start_ev);
    REQUIRE_TRUE(start_ev->next != nullptr);
    CHECK_EQ((int)start_ev->next->type, (int)ScriptNode::Type::say);
    CHECK_TRUE(start_ev->next->say[0] != '\0');

    for (auto &place : iter(disp.world.places))
    {
        if (place.interior)
        {
            ScriptNode *pev = script->get_place_event(&place);
            REQUIRE_TRUE(pev != nullptr);
            REQUIRE_TRUE(pev->next != nullptr);
            if (pev->next->type == ScriptNode::Type::yesno)
            {
                REQUIRE_TRUE(pev->next->yesno.yes != nullptr);
                REQUIRE_TRUE(pev->next->yesno.no != nullptr);
                ScriptNode *give = pev->next->yesno.yes->next;
                REQUIRE_TRUE(give != nullptr);
                CHECK_EQ((int)give->type, (int)ScriptNode::Type::give_item);
                CHECK_STREQ(give->say, "Quartz Crystal");
                ScriptNode *tp = give->next;
                REQUIRE_TRUE(tp != nullptr);
                CHECK_EQ((int)tp->type, (int)ScriptNode::Type::teleport);
                REQUIRE_TRUE(tp->next != nullptr);
                CHECK_EQ((int)tp->next->type, (int)ScriptNode::Type::say);
            }
        }
    }

    disp.destroy();
}

TEST(Physics, detect_collisions_reports_overlaps_closest_first)
{
    PhysicsWorld physics = {};
    TableId far = physics.bodies.allocate({{1.5f, 0, 2, 2}, true, false});
    physics.bodies.allocate({{50, 50, 2, 2}, true, false}); // No overlap
    TableId mover = physics.bodies.allocate({{0, 0, 2, 2}, true, true});
    TableId near = physics.bodies.allocate({{0.5f, 0, 2, 2}, true, false});

    PhysicsManifolds manifolds = physics.detect_collisions();

    TableId hits[2] = {};
    int count = 0;
    for (auto [id, manifold] : iter(manifolds.manifolds))
    {
        CHECK(manifold.first == mover);
        if (count < 2)
        {
            hits[count] = manifold.second;
        }
        count++;
    }

    CHECK_EQ(count, 2);
    CHECK(hits[0] == near);
    CHECK(hits[1] == far);

    manifolds.manifolds.deinit();
    physics.bodies.deinit();
}

static Vector2 player_position(Playtest &playtest)
{
    return rect_center(
        playtest.physics.bodies.get_assert(playtest.player).area);
}

// Helper: hold a key in a playtest of an empty world for a number of frames
static Playtest run_playtest(int key, int frames, double fps)
{
    World world = World::create();
    world.first->place_object({Object::Type::player, 0, 0, 0});
    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;

    GuiTransition transition = GuiTransition::create();
    Input input = {};
    input.k[key].held = true;
    input.k[key].pressed = true;
    for (int i = 0; i < frames; i++)
    {
        int steps = playtest.advance_clock(1.0 / fps);
        playtest.simulate(input, transition, steps);
        input.k[key].pressed = false;
    }
    return playtest;
}

TEST(Playtest, SpeedDoesNotDependOnFrameRate)
{
    for (int fps : {30, 60, 75, 120, 144, 240})
    {
        Playtest playtest = run_playtest(SAPP_KEYCODE_D, fps * 2, fps);
        float x = player_position(playtest).x;

        // 120 steps of 0.2 tiles, give or take one step of rounding
        CHECK(fabsf(x - 24.0f) < 0.21f);
        // A day takes 10 minutes, so 2 seconds are 0.08 hours
        CHECK(fabsf(playtest.world.time_of_day - 12.08f) < 0.002f);
        playtest.destroy();
    }
}

TEST(Playtest, JumpIsNotLostInFramesWithoutSteps)
{
    // At 240 FPS the first frame, where the key is pressed, has no step.
    Playtest playtest = run_playtest(SAPP_KEYCODE_SPACE, 1, 240);
    CHECK(playtest.jump_pending);
    CHECK(playtest.player_vz == 0.0f);
    playtest.destroy();

    playtest = run_playtest(SAPP_KEYCODE_SPACE, 4, 240);
    CHECK(!playtest.jump_pending);
    CHECK(playtest.player_vz > 0.0f);
    playtest.destroy();
}

TEST(Playtest, LongStallIsNotCaughtUp)
{
    Playtest playtest = run_playtest(SAPP_KEYCODE_D, 1, 0.1);
    float x = player_position(playtest).x;
    CHECK(x > 0.0f);
    CHECK(x < 1.3f);
    playtest.destroy();
}

// The direction to a camera that looks at a globe from above the horizon
static Vector3 make_viewer(float yaw, float elevation)
{
    return Matrix4::rotate_y(-yaw * MATH_DEG_TO_RAD) *
           Vector3{0, sinf(elevation * MATH_DEG_TO_RAD),
                   -cosf(elevation * MATH_DEG_TO_RAD)};
}

TEST(Globe, LandsWithTheContinentTowardsTheViewer)
{
    for (float yaw : {0.0f, 180.0f})
    {
        for (float elevation : {-20.0f, 0.0f, 35.0f})
        {
            Vector3 viewer = make_viewer(yaw, elevation);
            for (const Continent &place : CONTINENTS)
            {
                float spin = globe_spin_facing(place.longitude, viewer);
                CHECK(spin >= 0.0f && spin < 360.0f);

                // Turning it either way moves the continent further away.
                float facing = vector3_dot(
                    viewer, globe_place_direction(spin, place.longitude,
                                                  place.latitude));
                for (float turn : {-90.0f, -10.0f, 10.0f, 90.0f, 180.0f})
                {
                    CHECK(facing >
                          vector3_dot(viewer, globe_place_direction(
                                                  spin + turn, place.longitude,
                                                  place.latitude)));
                }
            }
        }
    }
}

TEST(Globe, SpinsEastAndSlowsDown)
{
    // From the front, east is to the right.
    CHECK(globe_place_direction(10, -140, 0).x >
          globe_place_direction(0, -140, 0).x);

    GlobeSpin spin = GlobeSpin::create(350, 10);
    CHECK(fabsf(spin.to - spin.from - 740.0f) < 0.01f);
    CHECK(fabsf(spin.angle() - 350.0f) < 0.01f);

    spin.time = 100;
    CHECK(spin.done());
    CHECK(fabsf(spin.angle() - 10.0f) < 0.01f);
}

TEST(Playtest, GlobeLandsOnThePickedContinent)
{
    World world = World::create();
    world.first->place_object({Object::Type::player, 0, 0, 0});
    Object prop = {Object::Type::prop, 0, 2, 0};
    strcpy(prop.id, "globe");
    world.first->place_object(prop);
    strcpy(prop.id, "desk");
    prop.x = 1;
    world.first->place_object(prop);

    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;
    GuiTransition transition = GuiTransition::create();
    Input input = {};
    input.k[SAPP_KEYCODE_E].pressed = true;
    playtest.simulate(input, transition, 1);

    // The desk is closer, but there's nothing to do with it.
    GlobeCloseup &view = playtest.closeup;
    REQUIRE_TRUE(view.globe != nullptr);
    CHECK_STREQ(view.globe->id, "globe");

    // The world waits while the player looks at the globe.
    input = {};
    input.k[SAPP_KEYCODE_D].held = true;
    playtest.simulate(input, transition, 10);
    CHECK(fabsf(player_position(playtest).x) < 0.001f);

    playtest.spin_globe(3);
    CHECK_STREQ(CONTINENTS[view.continent].name, "Australia");
    playtest.advance_globe(60);
    CHECK(view.spinning);
    playtest.spin_globe(0); // Does nothing until it lands
    CHECK_EQ(view.continent, 3);
    playtest.advance_globe(240);
    CHECK_FALSE(view.spinning);

    Vector3 australia = globe_place_direction(view.globe->spin, 134, -25);
    CHECK(vector3_dot(australia, make_viewer(0, -20)) > 0.9f);

    // Surprises go through the other continents before any repeats.
    for (int i = 0; i < CONTINENT_COUNT - 1; i++)
    {
        unsigned before = view.visited;
        playtest.spin_globe();
        playtest.advance_globe(300);
        CHECK(view.visited != before);
    }
    CHECK_EQ(view.visited, (1u << CONTINENT_COUNT) - 1);

    int last = view.continent;
    playtest.spin_globe();
    CHECK(view.continent != last);

    playtest.destroy();
}

// The height of the lowest point of an object that is made of models
static float lowest_point(const GeneratedObject &object)
{
    float lowest = 100;
    for (size_t i = 0; i < object.num_components; i++)
    {
        const GeneratedObjectComponent &part = object.components[i];
        const char *path = nullptr;
        int submodel = 0;
        RawModel raw = {};
        if (!part.model || !find_model_source(part.model, &path, &submodel) ||
            !RawModel::load_gltf(path, raw))
        {
            return -100;
        }

        Matrix4 matrix = Matrix4::translate(part.pivot) *
                         Matrix4::rotate_z(-part.tilt) *
                         Matrix4::rotate_x(part.swing) *
                         Matrix4::translate(part.position - part.pivot);
        cgltf_primitive &mesh = raw.data->meshes[0].primitives[0];
        for (size_t j = 0; j < mesh.attributes_count; j++)
        {
            cgltf_accessor *positions = mesh.attributes[j].data;
            if (mesh.attributes[j].type != cgltf_attribute_type_position)
            {
                continue;
            }
            for (size_t k = 0; k < positions->count; k++)
            {
                Vector3 vertex;
                cgltf_accessor_read_float(positions, k, vertex.values, 3);
                lowest = fminf(lowest, (matrix * vertex).y);
            }
        }
        raw.deinit();
    }
    return lowest;
}

TEST(Characters, FeetStayOnTheGround)
{
    for (float swing : {-0.7f, -0.2f, 0.0f, 0.3f, 0.78f})
    {
        // The round edges of the shoes let them sink or float a tiny bit.
        CHECK(fabsf(lowest_point(genmesh_generate_npc({swing, 0}))) < 0.025f);
        CHECK(fabsf(lowest_point(genmesh_generate_animal({swing, 0}))) <
              0.025f);
    }
}

TEST(Characters, DancersStayOnTheGroundBetweenHops)
{
    for (float beat = 0; beat < 8; beat += 0.25f)
    {
        float hop = 0.07f * fabsf(sinf(beat * MATH_PI));
        float lowest = lowest_point(genmesh_generate_npc({0, 0, 1, beat}));
        CHECK(fabsf(lowest - hop) < 0.03f);
    }
}

TEST(Characters, DanceRepeatsWithoutAJump)
{
    CharacterMotion motion = {};
    motion.dancing = true;
    for (int i = 0; i < 120; i++)
    {
        motion.advance();
    }

    GeneratedObject last = genmesh_generate_npc(CharacterPose::create(motion, 0));
    Matrix4 last_matrix = character_matrix(motion);
    for (int i = 0; i < 300; i++)
    {
        motion.advance();
        GeneratedObject next =
            genmesh_generate_npc(CharacterPose::create(motion, 0));
        Matrix4 matrix = character_matrix(motion);
        Vector3 front = matrix * Vector3{0, 0, 1};
        CHECK(vector3_dot(front, last_matrix * Vector3{0, 0, 1}) > 0.98f);
        for (size_t j = 0; j < next.num_components; j++)
        {
            CHECK(fabsf(next.components[j].tilt - last.components[j].tilt) <
                  0.2f);
            CHECK(vector3_length(next.components[j].position -
                                    last.components[j].position) < 0.05f);
        }
        last = next;
        last_matrix = matrix;
    }
}

TEST(Characters, LooksAreVariedButStayTheSame)
{
    World world = World::create();
    Object *a = world.first->place_object({Object::Type::npc, 0, 1, 1});
    Object *b = world.first->place_object({Object::Type::npc, 0, 3, 1});
    REQUIRE_TRUE(a && b);
    CHECK(a->look != b->look);

    // Moving doesn't change what they look like.
    unsigned look = a->look;
    a->x = 7;
    CHECK_EQ(a->look, look);
    world.destroy();

    int different = 0;
    PersonLook first = find_person_look("", 0);
    for (unsigned seed = 1; seed <= 20; seed++)
    {
        PersonLook other = find_person_look("", seed * 73856093u);
        different += strcmp(other.hair_model, first.hair_model) != 0 ||
                     memcmp(&other.shirt, &first.shirt, sizeof(Color)) != 0;
    }
    CHECK(different >= 15);

    // The name decides, no matter where they are.
    CHECK_STREQ(find_person_look("Engineer", 1).head_extra, "hat_hard");
    CHECK_STREQ(find_person_look("Engineer", 2).head_extra, "hat_hard");
}

TEST(Characters, TurnTheShortWayAround)
{
    CharacterMotion motion = {};
    motion.facing = 170;
    motion.heading = -170;
    motion.advance();
    CHECK(motion.facing > 170.0f);
    for (int i = 0; i < 60; i++)
    {
        motion.advance();
    }
    CHECK(fabsf(motion.facing + 170.0f) < 0.1f);

    // The front of the model, +Z, ends up in the direction it walks.
    motion.facing = 90;
    CHECK((character_matrix(motion) * Vector3{0, 0, 1}).x > 0.999f);
}

TEST(Playtest, PlayerWalksAndThenStandsStill)
{
    Playtest playtest = run_playtest(SAPP_KEYCODE_D, 60, 60);
    Object *player = nullptr;
    for (auto &obj : iter(playtest.world.current->objects))
    {
        player = &obj;
    }
    REQUIRE_TRUE(player != nullptr);
    CHECK(fabsf(player->motion.facing - 90.0f) < 1.0f);
    CHECK(player->motion.walk > 0.95f);

    Input input = {};
    GuiTransition transition = GuiTransition::create();
    playtest.simulate(input, transition, 60);
    CHECK(fabsf(player->motion.facing - 90.0f) < 1.0f);
    CHECK(player->motion.walk < 0.01f);
    playtest.destroy();
}

TEST(Playtest, PlayerDancesUntilTheyDoSomethingElse)
{
    for (int key : {SAPP_KEYCODE_F, SAPP_KEYCODE_D, SAPP_KEYCODE_SPACE,
                    SAPP_KEYCODE_E})
    {
        Playtest playtest = run_playtest(SAPP_KEYCODE_F, 60, 60);
        Object *player = nullptr;
        for (auto &obj : iter(playtest.world.current->objects))
        {
            player = &obj;
        }
        REQUIRE_TRUE(player != nullptr);
        CHECK(player->motion.dancing);
        CHECK(player->motion.dance > 0.95f);
        // Towards the camera
        CHECK(fabsf(fabsf(player->motion.facing) - 180.0f) < 1.0f);

        Input input = {};
        GuiTransition transition = GuiTransition::create();
        input.k[key].pressed = input.k[key].held = true;
        playtest.simulate(input, transition, 1);
        input = {};
        playtest.simulate(input, transition, 60);
        CHECK_FALSE(player->motion.dancing);
        CHECK(player->motion.dance == 0.0f);
        playtest.destroy();
    }
}

TEST(Playtest, PeopleNearbyJoinTheDance)
{
    World world = World::create();
    world.first->place_object({Object::Type::player, 0, 0, 0});
    world.first->place_object({Object::Type::npc, 0, 3, 0});
    world.first->place_object({Object::Type::npc, 0, 30, 0});
    world.first->place_object({Object::Type::animal, 0, -3, 0});
    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;

    Object *player = nullptr, *near = nullptr, *far = nullptr, *sheep = nullptr;
    for (auto &obj : iter(playtest.world.current->objects))
    {
        (obj.type == Object::Type::player   ? player
         : obj.type == Object::Type::animal ? sheep
         : obj.x < 10                       ? near
                                            : far) = &obj;
    }
    REQUIRE_TRUE(player && near && far && sheep);

    GuiTransition transition = GuiTransition::create();
    Input input = {};
    input.k[SAPP_KEYCODE_F].pressed = true;
    playtest.simulate(input, transition, 1);
    input = {};
    float x = near->x, y = near->y;
    // Longer than anyone waits before they walk somewhere
    playtest.simulate(input, transition, 600);

    CHECK(player->motion.dancing);
    CHECK(near->motion.dancing);
    CHECK_FALSE(far->motion.dancing);
    CHECK_FALSE(sheep->motion.dancing);
    // In time with the player, and in place
    CHECK(fabsf(near->motion.beat - player->motion.beat) < 0.001f);
    CHECK(near->x == x && near->y == y);

    // Everyone stops when the player does.
    input.k[SAPP_KEYCODE_F].pressed = true;
    playtest.simulate(input, transition, 1);
    CHECK_FALSE(near->motion.dancing);
    playtest.destroy();
}

TEST(Playtest, PeopleFaceEachOtherToTalk)
{
    World world = World::create();
    world.first->place_object({Object::Type::player, 0, 0, 0});
    world.first->place_object({Object::Type::npc, 0, 3, 0});
    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;

    Input input = {};
    GuiTransition transition = GuiTransition::create();
    input.k[SAPP_KEYCODE_E].pressed = true;
    playtest.simulate(input, transition, 1);
    REQUIRE_TRUE(playtest.current != nullptr);
    for (int i = 0; i < 60; i++)
    {
        playtest.animate_characters();
    }

    for (auto &obj : iter(playtest.world.current->objects))
    {
        float expected = obj.type == Object::Type::player ? 90.0f : -90.0f;
        CHECK(fabsf(obj.motion.facing - expected) < 12.0f);
    }
    playtest.destroy();
}

// Helper: where the player ends up after holding keys for 2 seconds in a world
// with one object at (0, 0)
static Vector2 walk_at_object(Object object, Vector2 start,
                              std::initializer_list<int> keys)
{
    World world = World::create();
    world.first->place_object(object);
    world.first->objects.alloc({Object::Type::player, 0, start.x, start.y});
    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;

    GuiTransition transition = GuiTransition::create();
    Input input = {};
    for (int key : keys)
    {
        input.k[key].held = true;
    }
    playtest.simulate(input, transition, 120);
    Vector2 end = player_position(playtest);
    playtest.destroy();
    return end;
}

TEST(Collisions, PlayerStopsAtWhatIsDrawnFromEverySide)
{
    // A building is 8 wide, and the player's square is 0.8 wide.
    Object building = {Object::Type::building, 1, 0, 0};
    CHECK(fabsf(walk_at_object(building, {-10, 0}, {SAPP_KEYCODE_D}).x + 4.4f) <
          0.01f);
    CHECK(fabsf(walk_at_object(building, {10, 0}, {SAPP_KEYCODE_A}).x - 4.4f) <
          0.01f);
    CHECK(fabsf(walk_at_object(building, {0, 10}, {SAPP_KEYCODE_S}).y - 4.4f) <
          0.01f);

    // The model of a wall goes from 0 to 1.
    Object wall = {Object::Type::wall, 0, 0, 0};
    CHECK(fabsf(walk_at_object(wall, {-5, 0.5f}, {SAPP_KEYCODE_D}).x + 0.4f) <
          0.01f);
    CHECK(fabsf(walk_at_object(wall, {6, 0.5f}, {SAPP_KEYCODE_A}).x - 1.4f) <
          0.01f);
}

TEST(Collisions, PropsBlockTheWayUnlessTheyLieFlat)
{
    Object prop = {Object::Type::prop, 0, 0, 0};
    strcpy(prop.id, "desk");
    CHECK(fabsf(walk_at_object(prop, {-5, 0}, {SAPP_KEYCODE_D}).x + 0.85f) <
          0.01f);
    strcpy(prop.id, "pavement");
    CHECK(walk_at_object(prop, {-5, 0}, {SAPP_KEYCODE_D}).x > 10.0f);
}

TEST(Collisions, WalkingDiagonallyIsNotFaster)
{
    Object prop = {Object::Type::prop, 0, 0, 0};
    Vector2 end =
        walk_at_object(prop, {5, 5}, {SAPP_KEYCODE_D, SAPP_KEYCODE_W});
    CHECK(fabsf(vector2_length(end - Vector2{5, 5}) - 24.0f) < 0.01f);
}

TEST(Collisions, SlidesAlongARowOfWalls)
{
    World world = World::create();
    for (int x = -10; x < 40; x++)
    {
        world.first->place_object({Object::Type::wall, 0, (float)x, 2});
    }
    world.first->place_object({Object::Type::player, 0, 0, 0});
    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;
    GuiTransition transition = GuiTransition::create();
    Input input = {};
    input.k[SAPP_KEYCODE_D].held = true;
    input.k[SAPP_KEYCODE_W].held = true;
    playtest.simulate(input, transition, 120);

    // It gets as far as it would without the walls, 24 / sqrt(2).
    CHECK(fabsf(player_position(playtest).x - 16.97f) < 0.05f);
    CHECK(fabsf(player_position(playtest).y - 1.6f) < 0.01f);
    playtest.destroy();
}

TEST(Collisions, NobodyWalksIntoThingsInTheSampleTown)
{
    Dispatcher disp = generate_sample_world();
    int places = 0, walked = 0;
    float deepest = 0;
    for (int i = 0; i < 10; i++)
    {
        // Starts in the i-th place that has a player, if there are that many.
        World world = disp.world.clone();
        Place *start = nullptr;
        int index = 0;
        for (auto &place : iter(world.places))
        {
            for (auto &object : iter(place.objects))
            {
                if (object.type == Object::Type::player && index++ == i)
                {
                    start = &place;
                }
            }
        }
        if (!start)
        {
            world.destroy();
            break;
        }
        world.first = world.current = start;
        places++;

        Playtest playtest = Playtest::create(world);
        playtest.current = nullptr;
        GuiTransition transition = GuiTransition::create();
        Input input = {};
        for (int second = 0; second < 60; second++)
        {
            playtest.simulate(input, transition, 60);
            for (auto [id, npc] : iter(playtest.npcs))
            {
                walked += npc.path_index > 0;
                Vector2 pos =
                    rect_center(playtest.physics.bodies.get_assert(npc.body)
                                    .area);
                for (auto [other, body] : iter(playtest.physics.bodies))
                {
                    if (body.solid && !body.dynamic)
                    {
                        // How far the middle of the person is inside it
                        Vector2 low = pos - body.area.pos;
                        Vector2 high = body.area.pos + body.area.siz - pos;
                        deepest = fmaxf(deepest, fminf(fminf(low.x, low.y),
                                                       fminf(high.x, high.y)));
                    }
                }
            }
        }
        playtest.destroy();
    }
    CHECK(places >= 5);
    CHECK(walked > 100);
    CHECK_EQ(deepest, 0.0f);
    disp.destroy();
}

TEST(MathLesson, QuestionsAreFairAndFitOnTheBoard)
{
    for (int kind = 0; kind < SUM_KIND_COUNT; kind++)
    {
        for (unsigned seed = 0; seed < 300; seed++)
        {
            MathLesson lesson = MathLesson::create(seed);
            lesson.start((SumKind)kind);
            CHECK(lesson.stage == MathLesson::Stage::example);
            lesson.next();

            for (int i = 0; i < LESSON_QUESTIONS; i++)
            {
                CHECK_EQ(lesson.question, i);
                int right = 0;
                for (int c = 0; c < LESSON_CHOICES; c++)
                {
                    right += lesson.choices[c] == lesson.sum.answer();
                    CHECK(lesson.choices[c] >= 0);
                    CHECK(c == 0 || lesson.choices[c] > lesson.choices[c - 1]);
                }
                CHECK_EQ(right, 1);
                for (int j = 0; j < i; j++)
                {
                    CHECK(lesson.asked[j].a != lesson.sum.a ||
                          lesson.asked[j].b != lesson.sum.b);
                }

                lesson.dots = true;
                for (int c = 0; c < LESSON_CHOICES && !lesson.solved; c++)
                {
                    lesson.pick(c);
                }
                CHECK(lesson.solved);

                GeneratedObject writing = genmesh_generate_lesson(lesson);
                for (size_t part = 0; part < writing.num_components; part++)
                {
                    const GeneratedObjectComponent &component =
                        writing.components[part];
                    // The board without its frame, and above the tray
                    CHECK(fabsf(component.position.x) < 0.42f);
                    CHECK(component.position.y > 0.57f);
                    CHECK(component.position.y < 1.15f);
                }
                lesson.next();
            }
            CHECK(lesson.stage == MathLesson::Stage::finished);
        }
    }
}

TEST(MathLesson, DotsAddUpToTheSum)
{
    auto count = [](const MathLesson &lesson, const char *model) {
        GeneratedObject writing = genmesh_generate_lesson(lesson);
        int result = 0;
        for (size_t i = 0; i < writing.num_components; i++)
        {
            result += strcmp(writing.components[i].model, model) == 0;
        }
        return result;
    };

    MathLesson lesson = MathLesson::create(1);
    lesson.start(SumKind::add); // 3 + 2
    CHECK_EQ(count(lesson, "chalk_dot"), 5);
    lesson.start(SumKind::subtract); // 5 - 2
    CHECK_EQ(count(lesson, "chalk_dot") - count(lesson, "chalk_times"), 3);
    lesson.start(SumKind::multiply); // 3 * 4
    CHECK_EQ(count(lesson, "chalk_dot"), 12);

    // The biggest one still fits in an object.
    lesson.sum = {SumKind::multiply, 10, 10};
    CHECK_EQ(count(lesson, "chalk_dot"), 100);
}

TEST(MathLesson, WrongAnswersGiveHelpAndCostTheFirstTry)
{
    MathLesson lesson = MathLesson::create(7);
    lesson.start(SumKind::add);
    lesson.next();
    int right = 0;
    while (lesson.choices[right] != lesson.sum.answer())
    {
        right++;
    }

    lesson.next(); // Does nothing until it's answered
    CHECK_EQ(lesson.question, 0);
    CHECK_FALSE(lesson.dots);
    lesson.pick((right + 1) % LESSON_CHOICES);
    CHECK_FALSE(lesson.solved);
    CHECK(lesson.dots);
    lesson.pick(right);
    CHECK(lesson.solved);
    CHECK_EQ(lesson.first_tries, 0);

    for (int i = 1; i < LESSON_QUESTIONS; i++)
    {
        lesson.next();
        for (int c = 0; c < LESSON_CHOICES; c++)
        {
            if (lesson.choices[c] == lesson.sum.answer())
            {
                lesson.pick(c);
                break;
            }
        }
    }
    lesson.next();
    CHECK(lesson.stage == MathLesson::Stage::finished);
    CHECK_EQ(lesson.first_tries, LESSON_QUESTIONS - 1);
}

TEST(Playtest, BlackboardStartsALesson)
{
    World world = World::create();
    world.first->place_object({Object::Type::player, 0, 0, 0});
    Object prop = {Object::Type::prop, 0, 2, 0};
    strcpy(prop.id, "blackboard");
    world.first->place_object(prop);

    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;
    GuiTransition transition = GuiTransition::create();
    Input input = {};
    input.k[SAPP_KEYCODE_E].pressed = true;
    playtest.simulate(input, transition, 1);
    REQUIRE_TRUE(playtest.closeup_object() != nullptr);
    CHECK_STREQ(playtest.closeup_object()->id, "blackboard");

    // The drawing stays until the lesson starts.
    GeneratedObject parts = {};
    CHECK_FALSE(playtest.closeup_parts(parts));
    playtest.board_closeup.lesson.start(SumKind::add);
    CHECK(playtest.closeup_parts(parts));
    playtest.destroy();
}

TEST(BalancePuzzle, HasOneHookThatBalances)
{
    for (unsigned seed = 0; seed < 500; seed++)
    {
        BalancePuzzle puzzle = BalancePuzzle::create(seed);
        CHECK_EQ(puzzle.difference(), 0);
        puzzle.next();
        for (int i = 0; i < BALANCE_PUZZLES; i++)
        {
            CHECK_EQ(puzzle.number, i);
            CHECK_EQ(puzzle.left_count, i < 3 ? 1 : 2);
            puzzle.next(); // Does nothing until it's solved
            CHECK_EQ(puzzle.number, i);

            int solutions = 0;
            for (int hook = 1; hook <= BALANCE_STEPS && !puzzle.solved(); hook++)
            {
                puzzle.hang(hook);
                solutions += puzzle.solved();
            }
            CHECK_EQ(solutions, 1);
            puzzle.next();
        }
        CHECK(puzzle.stage == BalancePuzzle::Stage::finished);
    }
}

TEST(BalancePuzzle, HeavierSideGoesDownAndSettles)
{
    BalancePuzzle puzzle = BalancePuzzle::create(1);
    puzzle.next();
    // Nothing hangs on the right yet, so it goes up.
    for (int i = 0; i < 180; i++)
    {
        puzzle.advance(1 / 60.0f);
    }
    CHECK(puzzle.settled());
    CHECK(puzzle.angle > 0.05f);

    // It's drawn that way too, like a box that sticks out to the right.
    GeneratedObject beam = {};
    beam.push_colored_box({{0.9f, -0.1f, -0.1f}, {1.1f, 0.1f, 0.1f}}, {});
    beam.tilt_last({0, 0, 0}, puzzle.angle);
    Vector3 end = {};
    GenSink sink = {[](void *user, const GenDraw &draw) {
                        *(Vector3 *)user = draw.matrix * Vector3{0, 0, 0};
                    },
                    &end};
    genobj_emit_object(sink, GenResources{}, beam);
    CHECK(fabsf(end.y - sinf(puzzle.angle)) < 0.001f);

    for (int hook = 1; hook <= BALANCE_STEPS && !puzzle.solved(); hook++)
    {
        puzzle.hang(hook);
    }
    CHECK_FALSE(puzzle.settled());
    for (int i = 0; i < 240; i++)
    {
        puzzle.advance(1 / 60.0f);
    }
    CHECK(puzzle.settled());
    CHECK(fabsf(puzzle.angle) < 0.01f);
    CHECK(genmesh_generate_balance(puzzle).num_components > 11);
}

TEST(MoleculePuzzle, MoleculesFollowTheRulesOfBonds)
{
    for (const Molecule &molecule : MOLECULES)
    {
        int bonds[MAX_ATOMS] = {};
        for (int i = 0; i < molecule.bond_count; i++)
        {
            bonds[molecule.bonds[i].from] += molecule.bonds[i].order;
            bonds[molecule.bonds[i].to] += molecule.bonds[i].order;
        }
        for (int i = 0; i < molecule.atom_count; i++)
        {
            CHECK_EQ(bonds[i], ATOM_BONDS[(int)molecule.atoms[i].kind]);
        }

        // The formula has the same atoms.
        int counted[ATOM_KIND_COUNT] = {};
        for (const char *c = molecule.formula; *c; c++)
        {
            int kind = (int)(strchr("HCNO", *c) - "HCNO");
            bool many = c[1] >= '0' && c[1] <= '9';
            counted[kind] += many ? c[1] - '0' : 1;
            c += many;
        }
        for (int i = 0; i < ATOM_KIND_COUNT; i++)
        {
            CHECK_EQ(counted[i], molecule.count((AtomKind)i));
        }
    }
}

TEST(MoleculePuzzle, BuildsOnlyWithTheRightAtoms)
{
    MoleculePuzzle puzzle = MoleculePuzzle::create();
    puzzle.next();
    CHECK_STREQ(MOLECULES[puzzle.number].name, "Water");
    puzzle.add(AtomKind::hydrogen);
    puzzle.add(AtomKind::oxygen);
    puzzle.build();
    CHECK_FALSE(puzzle.built);
    CHECK(puzzle.mistaken_kind == AtomKind::hydrogen);
    CHECK_EQ(puzzle.mistake, -1);
    puzzle.add(AtomKind::hydrogen);
    puzzle.build();
    CHECK(puzzle.built);
    CHECK_EQ(puzzle.first_tries, 0);
    CHECK_EQ(puzzle.place_of(0), 1);
    CHECK_EQ(puzzle.place_of(1), 0);
    CHECK_EQ(puzzle.place_of(2), 2);

    while (true)
    {
        puzzle.advance(2);
        GeneratedObject parts = genmesh_generate_molecules(puzzle);
        for (size_t i = 0; i < parts.num_components; i++)
        {
            CHECK(fabsf(parts.components[i].position.x) < 0.4f);
            CHECK(parts.components[i].position.y > 0.57f);
            CHECK(parts.components[i].position.y < 1.15f);
        }
        puzzle.next();
        if (puzzle.finished())
        {
            break;
        }
        const Molecule &molecule = MOLECULES[puzzle.number];
        for (int i = 0; i < molecule.atom_count; i++)
        {
            puzzle.add(molecule.atoms[i].kind);
        }
        puzzle.build();
        CHECK(puzzle.built);
    }
    CHECK_EQ(puzzle.first_tries, MOLECULE_COUNT - 2);
}

TEST(PeaPuzzle, ChildrenFollowMendelsLaws)
{
    // From two white genes to two purple ones, for both parents
    const int expected[3][3] = {{0, 2, 4}, {2, 3, 4}, {4, 4, 4}};
    for (int left = 0; left < 3; left++)
    {
        for (int top = 0; top < 3; top++)
        {
            CHECK_EQ(count_purple_children(left, top), expected[left][top]);
        }
    }
}

TEST(PeaPuzzle, HasOneAnswerAndCanBeFinished)
{
    for (unsigned seed = 0; seed < 500; seed++)
    {
        PeaPuzzle puzzle = PeaPuzzle::create(seed);
        puzzle.next();
        int last_left = -1, last_top = -1;
        for (int i = 0; i < PEA_PUZZLES; i++)
        {
            CHECK_EQ(puzzle.number, i);
            CHECK_EQ(puzzle.about_parent(), i >= PEA_PREDICTIONS);
            CHECK(puzzle.left != last_left || puzzle.top != last_top);
            last_left = puzzle.left;
            last_top = puzzle.top;
            puzzle.next(); // Does nothing until it's solved
            CHECK_EQ(puzzle.number, i);

            if (puzzle.about_parent())
            {
                // Only one kind of parent gives these children.
                int parents = 0;
                for (int left = 0; left < 3; left++)
                {
                    parents += count_purple_children(left, puzzle.top) ==
                               puzzle.purple_children();
                }
                CHECK_EQ(parents, 1);
            }

            // Every other one gets a wrong answer first.
            int answer = puzzle.answer();
            if (i % 2)
            {
                puzzle.pick((answer + 1) % puzzle.choice_count());
                CHECK_FALSE(puzzle.solved);
            }
            puzzle.pick(answer);
            CHECK(puzzle.solved);
            puzzle.advance(5);
            CHECK(puzzle.bloom == 1);
            puzzle.next();
        }
        CHECK(puzzle.stage == PeaPuzzle::Stage::finished);
        CHECK_EQ(puzzle.first_tries, 3);
        puzzle.next();
        CHECK(puzzle.stage == PeaPuzzle::Stage::finished);
    }
}

TEST(PeaPuzzle, SlateHidesTheAnswer)
{
    auto count = [](const PeaPuzzle &puzzle, const char *model) {
        GeneratedObject parts = genmesh_generate_peas(puzzle);
        int result = 0;
        for (size_t i = 0; i < parts.num_components; i++)
        {
            const char *name = parts.components[i].model;
            result += name && strcmp(name, model) == 0;
        }
        return result;
    };

    PeaPuzzle puzzle = PeaPuzzle::create(1);
    puzzle.next();
    CHECK_EQ(count(puzzle, "pea_flower"), 2);
    CHECK_EQ(count(puzzle, "atom"), 4);
    // A wrong answer shows the genes of the children, but not their flowers.
    puzzle.pick(0);
    CHECK_EQ(count(puzzle, "pea_flower"), 2);
    CHECK_EQ(count(puzzle, "atom"), 12);
    puzzle.pick(puzzle.answer());
    puzzle.advance(5);
    CHECK_EQ(count(puzzle, "pea_flower"), 6);

    while (!puzzle.about_parent())
    {
        puzzle.pick(puzzle.answer());
        puzzle.next();
    }
    CHECK_EQ(count(puzzle, "pea_flower"), 5);
    CHECK_EQ(count(puzzle, "atom"), 2);
    puzzle.pick(puzzle.answer());
    CHECK_EQ(count(puzzle, "pea_flower"), 6);
    CHECK_EQ(count(puzzle, "atom"), 12);
}

// Puts the player next to the first object with this ID, and uses it with E.
static Playtest use_in_brno(const char *id, float time_of_day)
{
    Dispatcher disp = generate_sample_world();
    World world = disp.world.clone();
    disp.destroy();
    world.time_of_day = time_of_day;
    Object *target = nullptr;
    for (auto &place : iter(world.places))
    {
        for (auto &object : iter(place.objects))
        {
            if (!target && strcmp(object.id, id) == 0)
            {
                target = &object;
                world.first = world.current = &place;
            }
        }
    }
    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;
    PhysicsBody &player = playtest.physics.bodies.get_assert(playtest.player);
    player.area.pos =
        Vector2{target->x, target->y + 1.4f} - player.area.siz * 0.5f;
    return playtest;
}

static void press_e(Playtest &playtest)
{
    playtest.current = nullptr;
    GuiTransition transition = GuiTransition::create();
    Input input = {};
    input.k[SAPP_KEYCODE_E].pressed = true;
    playtest.simulate(input, transition, 1);
}

TEST(PotionPuzzle, CanAlwaysBeSolvedWithoutAMistake)
{
    for (unsigned seed = 0; seed < 300; seed++)
    {
        PotionPuzzle puzzle = PotionPuzzle::create(seed);
        CHECK(puzzle.stage == PotionPuzzle::Stage::example);
        const char *last_mystery = nullptr;
        puzzle.next();
        for (int i = 0; i < POTION_PUZZLES; i++)
        {
            CHECK_EQ(puzzle.number, i);
            CHECK_FALSE(puzzle.solved);
            puzzle.next(); // Does nothing until it's solved
            CHECK_EQ(puzzle.number, i);
            if (puzzle.about_mystery())
            {
                CHECK(puzzle.mystery.name != last_mystery);
                last_mystery = puzzle.mystery.name;
                CHECK_EQ(puzzle.level, puzzle.mystery.level);
                puzzle.add(1); // Mysteries aren't mixed.
                CHECK_EQ(puzzle.level, puzzle.mystery.level);
                puzzle.pick(puzzle.answer());
            }
            else
            {
                CHECK(puzzle.level != puzzle.target);
                for (int spoon = 0; spoon < puzzle.needed; spoon++)
                {
                    CHECK_FALSE(puzzle.solved);
                    puzzle.add(puzzle.target > puzzle.level ? 1 : -1);
                    puzzle.advance(5);
                }
            }
            CHECK(puzzle.solved);
            puzzle.next();
        }
        CHECK(puzzle.stage == PotionPuzzle::Stage::finished);
        CHECK_EQ(puzzle.perfect, POTION_PUZZLES);
    }
}

TEST(PotionPuzzle, SpareSpoonsAndWrongAnswersAreMistakes)
{
    PotionPuzzle puzzle = PotionPuzzle::create(1);
    puzzle.next();
    int side = puzzle.target > 0 ? 1 : -1;
    puzzle.add(-side);
    CHECK_FALSE(puzzle.fizzes()); // There's nothing to cancel out yet.
    puzzle.add(-side); // Too soon, the one before is still falling in.
    CHECK_EQ(puzzle.spoons, 1);
    puzzle.advance(5);
    puzzle.add(side);
    CHECK(puzzle.fizzes());
    while (!puzzle.solved)
    {
        puzzle.advance(5);
        puzzle.add(side);
    }
    CHECK_EQ(puzzle.spoons, 4);
    CHECK_EQ(puzzle.perfect, 0);

    puzzle.advance(5);
    puzzle.next();
    CHECK(puzzle.about_mystery());
    puzzle.pick((puzzle.answer() + 1) % 3);
    CHECK_FALSE(puzzle.solved);
    puzzle.pick(puzzle.answer());
    CHECK(puzzle.solved);
    CHECK_EQ(puzzle.perfect, 0);

    // It can't get more colorful than the last glass.
    puzzle.next();
    int level = puzzle.level;
    puzzle.add(level > 0 ? 1 : -1);
    CHECK_EQ(puzzle.level, level);
    CHECK_EQ(puzzle.spoons, 1);
}

TEST(PotionPuzzle, StarShowsWhatToMix)
{
    auto star = [](const PotionPuzzle &puzzle) {
        GeneratedObject parts = genmesh_generate_potion(puzzle);
        for (size_t i = 0; i < parts.num_components; i++)
        {
            if (strcmp(parts.components[i].model, "potion_star") == 0)
            {
                return parts.components[i].position.x;
            }
        }
        return 100.0f;
    };
    PotionPuzzle puzzle = PotionPuzzle::create(4);
    CHECK_EQ(star(puzzle), 100.0f);
    puzzle.next();
    CHECK(star(puzzle) * puzzle.target > 0);
    puzzle.number = 1;
    CHECK_EQ(star(puzzle), 100.0f);

    // Even with all the foam, everything fits and has a model.
    puzzle.last_level = 1;
    puzzle.last_spoon = -1;
    for (float mixing : {0.1f, 0.6f, 1.0f})
    {
        puzzle.mixing = mixing;
        GeneratedObject parts = genmesh_generate_potion(puzzle);
        CHECK(parts.num_components < COMPONENT_COUNT);
        for (size_t i = 0; i < parts.num_components; i++)
        {
            const char *path = nullptr;
            int submodel = 0;
            CHECK(find_model_source(parts.components[i].model, &path, &submodel));
        }
    }

    // Every color of the potion is a different one.
    for (int level = -POTION_REACH; level < POTION_REACH; level++)
    {
        Color a = potion_color((float)level), b = potion_color(level + 1.0f);
        CHECK(abs(a.r - b.r) + abs(a.g - b.g) + abs(a.b - b.b) > 60);
    }
}

TEST(Playtest, LastPotionGoesIntoTheInventory)
{
    Playtest playtest = use_in_brno("cauldron", 12);
    press_e(playtest);
    REQUIRE_TRUE(playtest.puzzle_closeup.object != nullptr);
    PotionPuzzle &puzzle = playtest.puzzle_closeup.potion;
    for (int i = 0; i <= POTION_PUZZLES; i++)
    {
        CHECK_FALSE(playtest.world.player_inventory.has_item(
            "Color-Changing Potion", 1));
        puzzle.solved = true;
        playtest.next_potion();
    }
    CHECK(puzzle.stage == PotionPuzzle::Stage::finished);
    playtest.next_potion();
    CHECK(playtest.world.player_inventory.has_item("Color-Changing Potion", 1));
    CHECK_FALSE(
        playtest.world.player_inventory.has_item("Color-Changing Potion", 2));
    playtest.destroy();
}

TEST(Trees, EveryKindGrowsAndNoneIsDark)
{
    std::vector<std::string> kinds;
    for (int x = -30; x <= 30; x++)
    {
        for (int y = -30; y <= 30; y++)
        {
            GeneratedObject tree = genmesh_generate_tree(
                object_look((float)x, (float)y));
            CHECK_EQ(tree.num_components, 1);
            const GeneratedObjectComponent &part = tree.components[0];
            CHECK(part.color.r > 200);
            const char *path = nullptr;
            int submodel = 0;
            CHECK(find_model_source(part.model, &path, &submodel));
            if (std::find(kinds.begin(), kinds.end(), part.model) ==
                kinds.end())
            {
                kinds.push_back(part.model);
            }
        }
    }
    CHECK_EQ(kinds.size(), 3);
}

TEST(Flight, NothingSticksOutOfTheHeightsOfBuildings)
{
    for (size_t style = 0; style <= BUILDING_ID_COUNT; style++)
    {
        const char *id = style < BUILDING_ID_COUNT ? BUILDING_IDS[style] : "";
        for (int floors : {1, 2, 3, 5})
        {
            GeneratedObject building = genmesh_generate_building(floors, id, 7);
            float highest = 0, most = 0;
            auto check = [&](Vector3 point) {
                float height = building_height(floors, id, 7, {point.x, point.z});
                highest = fmaxf(highest, point.y);
                most = fmaxf(most, height);
                // Flags and thin tips may stick out a bit.
                CHECK(point.y <= height + 0.25f || point.y < 0.5f);
            };
            for (size_t i = 0; i < building.num_components; i++)
            {
                const GeneratedObjectComponent &part = building.components[i];
                if (!part.model)
                {
                    for (float x : {part.box.min.x, part.box.max.x})
                        for (float z : {part.box.min.z, part.box.max.z})
                            check({x, part.box.max.y, z});
                    continue;
                }
                const char *path = nullptr;
                int submodel = 0;
                REQUIRE_TRUE(find_model_source(part.model, &path, &submodel));
                RawModel raw = {};
                REQUIRE_TRUE(RawModel::load_gltf(path, raw));
                for (size_t a = 0; a < raw.data->accessors_count; a++)
                {
                    cgltf_accessor &accessor = raw.data->accessors[a];
                    if (!accessor.has_max) // Only positions have it.
                        continue;
                    for (size_t v = 0; v < accessor.count; v++)
                    {
                        float p[3];
                        cgltf_accessor_read_float(&accessor, v, p, 3);
                        check(Vector3{p[0], p[1], p[2]} + part.position);
                    }
                }
                raw.deinit();
            }
            // And they aren't much higher than the building.
            CHECK(most < highest + 1);
        }
    }
}

static void fly_for(Playtest &playtest, std::initializer_list<int> keys,
                    int steps)
{
    GuiTransition transition = GuiTransition::create();
    Input input = {};
    for (int key : keys)
    {
        input.k[key].held = true;
    }
    for (int i = 0; i < steps; i++)
    {
        playtest.current = nullptr;
        playtest.simulate(input, transition, 1);
    }
}

TEST(Flight, TakesOffFliesOverRoofsAndLands)
{
    Playtest playtest = use_in_brno("broomstick", 12);
    auto at = [&](float x, float y) {
        PhysicsBody &body = playtest.physics.bodies.get_assert(playtest.player);
        body.area.pos = Vector2{x, y} - body.area.siz * 0.5f;
    };
    auto brooms = [&] {
        int count = 0;
        for (auto &object : iter(playtest.world.current->objects))
        {
            count += strcmp(object.id, "broomstick") == 0;
        }
        return count;
    };
    press_e(playtest);
    REQUIRE_TRUE(playtest.flying);
    CHECK_EQ(brooms(), 0);

    // West of the town hall, which is in the way until the broom is higher
    at(6, 0);
    fly_for(playtest, {SAPP_KEYCODE_D}, 120);
    CHECK(player_position(playtest).x < 10);
    fly_for(playtest, {SAPP_KEYCODE_SPACE}, 120);
    float height = playtest.player_object()->z;
    CHECK(height > 9.5f);
    fly_for(playtest, {SAPP_KEYCODE_D}, 20);
    CHECK(player_position(playtest).x > 11);

    // It doesn't sink into the roof, and can't land there.
    fly_for(playtest, {SAPP_KEYCODE_LEFT_SHIFT}, 200);
    CHECK(playtest.player_object()->z > 9);
    CHECK_FALSE(playtest.can_land());
    press_e(playtest);
    CHECK_FALSE(playtest.landing);

    // Nor on water, and doors stay closed for people in the air.
    at(-6, -16);
    CHECK_FALSE(playtest.can_land());
    at(0, 13.5f);
    press_e(playtest);
    CHECK(playtest.switch_target == nullptr);

    playtest.landing = false;
    at(0, 8);
    press_e(playtest);
    CHECK(playtest.landing);
    fly_for(playtest, {SAPP_KEYCODE_D}, 300);
    CHECK_FALSE(playtest.flying);
    CHECK_EQ(playtest.player_object()->z, 0.0f);
    CHECK_EQ(brooms(), 1);
    float x = player_position(playtest).x;
    CHECK(x > 0.5f); // They walk again after they land.

    // The broom is there to take off again.
    fly_for(playtest, {}, 5);
    at(0, 8);
    press_e(playtest);
    CHECK(playtest.flying);
    playtest.destroy();
}

TEST(Flight, NobodyEndsUpInsideABuilding)
{
    for (unsigned seed = 0; seed < 8; seed++)
    {
        Playtest playtest = use_in_brno("broomstick", 12);
        press_e(playtest);
        Random random = Random::create(seed);
        for (int i = 0; i < 150; i++)
        {
            const int ways[] = {SAPP_KEYCODE_W, SAPP_KEYCODE_A, SAPP_KEYCODE_S,
                                SAPP_KEYCODE_D};
            const int lifts[] = {SAPP_KEYCODE_SPACE, SAPP_KEYCODE_C};
            fly_for(playtest,
                    {ways[random.range(0, 3)], ways[random.range(0, 3)],
                     lifts[random.range(0, 1)]},
                    20);
            Object *player = playtest.player_object();
            if (player->z >= 1)
            {
                CHECK(player->z >= height_under(*playtest.world.current,
                                                {player->x, player->y}));
            }
            CHECK(player->z <= FLIGHT_CEILING);
        }
        playtest.destroy();
    }
}

TEST(Flight, EveryStarCanBeCaughtAndTellsSomething)
{
    Playtest playtest = use_in_brno("broomstick", 12);
    press_e(playtest);
    std::vector<Vector3> stars;
    for (auto &object : iter(playtest.world.current->objects))
    {
        if (strcmp(object.id, STAR_ID) == 0)
        {
            stars.push_back({object.x, object.z, object.y});
            CHECK(strstr(star_fact(*playtest.world.current, object), "map") ==
                  nullptr);
        }
    }
    CHECK_EQ(stars.size(), 5);
    for (Vector3 star : stars)
    {
        // Comes from the south, at the height of the star.
        PhysicsBody &body = playtest.physics.bodies.get_assert(playtest.player);
        body.area.pos = Vector2{star.x, star.z - 8} - body.area.siz * 0.5f;
        playtest.player_object()->z = fminf(star.y, FLIGHT_CEILING);
        playtest.current = nullptr;
        for (int i = 0; i < 60 && !playtest.current; i++)
        {
            playtest.fly({0, 1}, 0);
        }
        REQUIRE_TRUE(playtest.current != nullptr);
        CHECK(strlen(playtest.current->say) < sizeof(ScriptNode::say) - 1);
    }
    CHECK(strstr(playtest.current->say, "last star") != nullptr);
    CHECK(playtest.world.player_inventory.has_item("Star", 5));
    playtest.destroy();
}

TEST(Flight, ThingsInTheAirDontTakeUpSpace)
{
    Dispatcher disp = make_test_dispatcher();
    Place *place = disp.world.current;
    REQUIRE_TRUE(place->place_object({Object::Type::building, 3, 0, 0}));
    Object star = {Object::Type::prop, 0, 0, 0, 12};
    strcpy(star.id, STAR_ID);
    REQUIRE_TRUE(place->place_object(star));
    CHECK(place->get_object_at(0, 0)->type == Object::Type::building);
    CHECK_FALSE(is_walkable(place, {0, 0}));
    place->remove_object(0, 0, Object::Type::prop);
    CHECK_FALSE(place->can_place_objtype(Object::Type::prop, 0, 0));
    disp.destroy();
}

TEST(Playtest, PuzzlesOpenAtTheirProps)
{
    for (const char *id : {"balance", "molecules", "pea_plants", "cauldron"})
    {
        World world = World::create();
        world.first->place_object({Object::Type::player, 0, 0, 0});
        Object prop = {Object::Type::prop, 0, 2, 0};
        strcpy(prop.id, id);
        world.first->place_object(prop);

        Playtest playtest = Playtest::create(world);
        playtest.current = nullptr;
        GuiTransition transition = GuiTransition::create();
        Input input = {};
        input.k[SAPP_KEYCODE_E].pressed = true;
        playtest.simulate(input, transition, 1);
        REQUIRE_TRUE(playtest.closeup_object() != nullptr);
        CHECK_STREQ(playtest.closeup_object()->id, id);
        CHECK(playtest.puzzle_closeup.at(id));
        GeneratedObject parts = {};
        CHECK(playtest.closeup_parts(parts));
        playtest.destroy();
    }
}

TEST(PlantGrowth, NeedsWaterAndThenLight)
{
    const float NOON = 12, NIGHT = 23;
    PlantGrowth growth = {};
    growth.pour_water();
    growth.advance(1, NOON);
    CHECK(growth.grown == 0); // Nothing is planted.

    growth = {};
    growth.plant(Crop::carrots);
    growth.advance(5, NOON);
    CHECK(growth.grown == 0); // It's dry.

    // Seeds sprout in the dark.
    growth.pour_water();
    growth.advance(1, NIGHT);
    growth.advance(1, NIGHT);
    CHECK(growth.sprouted());
    float sprouted = growth.grown;
    growth.advance(0.5f, NIGHT);
    CHECK(growth.grown == sprouted); // Leaves need light.
    growth.advance(0.25f, NOON);
    CHECK(growth.grown > sprouted);

    growth.advance(3, NIGHT);
    CHECK(growth.water == 0);
    float dry = growth.grown;
    growth.advance(1, NOON);
    CHECK(growth.grown == dry);

    // Something that grows can't be planted over.
    growth.plant(Crop::tomatoes);
    CHECK(growth.crop == Crop::carrots);
}

TEST(PlantGrowth, LooksDifferentAsItGrows)
{
    for (int crop = 1; crop < CROP_COUNT; crop++)
    {
        for (int percent = 0; percent <= 100; percent++)
        {
            PlantGrowth growth = {(Crop)crop, percent / 100.0f, 0.5f};
            GeneratedObject object = genmesh_generate_growth(growth);
            CHECK(object.num_components >= 5);
            for (size_t i = 0; i < object.num_components; i++)
            {
                const char *model = object.components[i].model;
                const char *path = nullptr;
                int submodel = 0;
                CHECK(!model || find_model_source(model, &path, &submodel));
            }
        }
    }
}

TEST(Playtest, PlayerGrowsAndHarvestsPlants)
{
    World world = World::create();
    world.first->place_object({Object::Type::player, 0, 0, 0});
    Object prop = {Object::Type::prop, 0, 2, 0};
    strcpy(prop.id, "seed_bed");
    world.first->place_object(prop);
    Playtest playtest = Playtest::create(world);
    playtest.current = nullptr;
    playtest.world.time_of_day = 7;

    GuiTransition transition = GuiTransition::create();
    Input input = {};
    input.k[SAPP_KEYCODE_E].pressed = true;
    playtest.simulate(input, transition, 1);
    Object *bed = playtest.closeup_object();
    REQUIRE_TRUE(bed != nullptr);
    CHECK_STREQ(bed->id, "seed_bed");
    playtest.harvest(bed); // There's nothing yet.
    CHECK_EQ(playtest.world.player_inventory.has_item("Tomato", 1), false);

    // It's ready within a day when it's watered in time.
    bed->growth.plant(Crop::tomatoes);
    int hours = 0;
    while (!bed->growth.ripe() && hours < 11)
    {
        if (bed->growth.water < 0.5f)
        {
            bed->growth.pour_water();
        }
        playtest.garden_closeup.waiting = 1;
        for (int i = 0; i < 60; i++)
        {
            playtest.advance_waiting(1);
        }
        hours++;
        CHECK(fabsf(playtest.world.time_of_day - (7 + hours)) < 0.01f);
    }
    CHECK(bed->growth.ripe());
    CHECK(hours >= 8);

    playtest.harvest(bed);
    CHECK(playtest.world.player_inventory.has_item("Tomato", 20));
    CHECK(bed->growth.crop == Crop::none);
    playtest.destroy();
}

TEST(Playtest, GardenPlantsTeachSomething)
{
    for (size_t i = 0; i < PROP_ID_COUNT; i++)
    {
        const char *fact = prop_fact(PROP_IDS[i]);
        if (!fact)
        {
            continue;
        }

        World world = World::create();
        world.first->place_object({Object::Type::player, 0, 0, 0});
        Object prop = {Object::Type::prop, 0, 2, 0};
        strcpy(prop.id, PROP_IDS[i]);
        world.first->place_object(prop);
        // Outdoors, the player flies the broom.
        world.first->interior = strcmp(prop.id, "broomstick") == 0;
        Playtest playtest = Playtest::create(world);
        playtest.current = nullptr;
        GuiTransition transition = GuiTransition::create();
        Input input = {};
        input.k[SAPP_KEYCODE_E].pressed = true;
        playtest.simulate(input, transition, 1);
        REQUIRE_TRUE(playtest.current != nullptr);
        // The whole text fits.
        CHECK_STREQ(playtest.current->say, fact);
        playtest.destroy();
    }
    CHECK_TRUE(prop_fact("beehive"));
    CHECK_FALSE(prop_fact("barrel"));
}

TEST(Playtest, EverybodyInBrnoHasTheirOwnLine)
{
    Dispatcher disp = generate_sample_world();
    int people = 0;
    for (auto &place : iter(disp.world.places))
    {
        for (auto &object : iter(place.objects))
        {
            if (object.type != Object::Type::npc)
            {
                continue;
            }
            people++;
            const char *line = npc_line(object.id);
            REQUIRE_TRUE(line != nullptr);
            // It fits with the name in front of it.
            CHECK(strlen(object.id) + strlen(": ") + strlen(line) <
                  sizeof(ScriptNode::say));
        }
    }
    CHECK(people >= 10);
    disp.destroy();
}

TEST(Playtest, TheClockDropsOneMarbleADay)
{
    Playtest playtest = use_in_brno("brno_clock", 10.5f);
    auto marbles = [&](int amount) {
        return playtest.world.player_inventory.has_item("Glass Marble", amount);
    };
    press_e(playtest);
    REQUIRE_TRUE(playtest.current != nullptr);
    CHECK_STREQ(playtest.current->say, prop_fact("brno_clock"));
    CHECK_FALSE(marbles(1));

    playtest.advance_time(1);
    press_e(playtest);
    CHECK(marbles(1));
    press_e(playtest);
    CHECK_FALSE(marbles(2));

    playtest.advance_time(1); // 12:30, too late
    press_e(playtest);
    CHECK_FALSE(marbles(2));
    for (int hour = 0; hour < 23; hour++)
    {
        playtest.advance_time(1);
    }
    press_e(playtest);
    CHECK(marbles(2));
    playtest.destroy();
}

TEST(Playtest, HeadmistressGivesAHatToWearEverywhere)
{
    Playtest playtest = use_in_brno("Headmistress", 12);
    press_e(playtest);
    REQUIRE_TRUE(playtest.current != nullptr);
    CHECK(strncmp(playtest.current->say, "Headmistress: ", 14) == 0);
    int players = 0;
    for (auto &place : iter(playtest.world.places))
    {
        for (auto &object : iter(place.objects))
        {
            if (object.type == Object::Type::player)
            {
                players++;
                CHECK_STREQ(object.id, WIZARD_ID);
            }
        }
    }
    CHECK_EQ(players, 8);

    auto wears_hat = [](const GeneratedObject &person) {
        for (size_t i = 0; i < person.num_components; i++)
        {
            if (strcmp(person.components[i].model, "hat_wizard") == 0)
            {
                return true;
            }
        }
        return false;
    };
    CHECK(wears_hat(genmesh_generate_player({}, WIZARD_ID)));
    CHECK_FALSE(wears_hat(genmesh_generate_player()));
    playtest.destroy();
}

TEST(Playtest, PlayerCanWalkToEverythingInBrno)
{
    Dispatcher disp = generate_sample_world();
    Playtest playtest = Playtest::create(disp.world.clone());
    auto reachable = [&](Vector2i to) {
        return !find_path([&](Vector2i point) { return playtest.can_stand(point); },
                          {0, -10}, to, 100000)
                    .empty();
    };
    int doors = 0;
    for (auto &object : iter(playtest.world.first->objects))
    {
        if (object.type == Object::Type::building)
        {
            doors++;
            CHECK(reachable({(int)object.x, (int)object.y - 5}));
        }
    }
    CHECK_EQ(doors, 7);
    // By the clock, the fountain, the stalls and the tram
    for (Vector2i point : {Vector2i{-7, -9}, {7, -10}, {4, -12}, {7, 5}})
    {
        CHECK(reachable(point));
    }
    playtest.destroy();
    disp.destroy();
}

TEST(Playtest, PlayerCanWalkAroundTheGarden)
{
    Dispatcher disp = generate_sample_world();
    Playtest playtest = Playtest::create(disp.world.clone());
    auto walkable = [&](Vector2i from, Vector2i to) {
        return !find_path([&](Vector2i point) { return playtest.can_stand(point); },
                          from, to)
                    .empty();
    };
    // In through the arch, to both sides of the garden, but not through a hedge
    CHECK(playtest.can_stand({30, 12}));
    CHECK_FALSE(playtest.can_stand({27, 12}));
    CHECK(walkable({20, 10}, {30, 13}));
    for (Vector2i point : {Vector2i{28, 15}, {28, 17}, {28, 19}, {32, 15},
                           {32, 17}, {32, 19}, {28, 22}, {32, 22}})
    {
        CHECK(walkable({30, 13}, point));
    }
    playtest.destroy();
    disp.destroy();
}

TEST(Playtest, EverythingToLearnFromCanBeUsed)
{
    Dispatcher disp = generate_sample_world();
    int used = 0;
    for (const char *id : {"blackboard", "globe", "balance", "molecules",
                           "pea_plants", "cauldron"})
    {
        World world = disp.world.clone();
        Object *prop = nullptr;
        for (auto &place : iter(world.places))
        {
            for (auto &object : iter(place.objects))
            {
                if (strcmp(object.id, id) == 0)
                {
                    prop = &object;
                    world.first = world.current = &place;
                }
            }
        }
        REQUIRE_TRUE(prop != nullptr);

        // Without the Teacher, who might be standing around
        Playtest playtest = Playtest::create(world);
        for (auto &object : iter(playtest.world.current->objects))
        {
            if (object.type == Object::Type::npc)
            {
                object.x = 1000;
            }
        }
        // In front of it, on the side that the camera shows
        PhysicsBody &player =
            playtest.physics.bodies.get_assert(playtest.player);
        player.area.pos = Vector2{prop->x, prop->y + 1.2f} - player.area.siz * 0.5f;
        CHECK_STREQ(playtest.find_interactable()->id, id);
        used++;
        playtest.destroy();
    }
    CHECK_EQ(used, 6);
    disp.destroy();
}
