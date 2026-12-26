#include "editor.hpp"
#include "catedu/core/storage/stack.hpp"
#include "catedu/genobj/building.hpp"
#include "catedu/genobj/bounds.hpp"
#include "catedu/genobj/deleter.hpp"
#include "catedu/genobj/render.hpp"
#include "catedu/genobj/tree.hpp"
#include "catedu/genobj/item.hpp"
#include "catedu/genobj/npc.hpp"
#include "catedu/genobj/animal.hpp"
#include "catedu/genobj/prop.hpp"
#include "catedu/genobj/water.hpp"
#include "catedu/genobj/high_grass.hpp"
#include "catedu/genobj/bridge.hpp"
#include "catedu/genobj/castle.hpp"
#include "catedu/gui/transition/transition.hpp"
#include "catedu/rendering/3d/pbr.hpp"
#include "catedu/scene/gltf_export.hpp"
#include "catedu/scene/render_world.hpp"
#include "catedu/scene/sample_world.hpp"
#include "catedu/scene/world_file.hpp"
#include "catedu/sys/input.hpp"
#include "catedu/ui/layout/autolayout.hpp"
#include "catedu/ui/rendering/core.hpp"
#include "catedu/ui/rendering/make_brush.hpp"
#include "catedu/ui/widgets.hpp"
#include "edit_building.hpp"
#include "offscreen.hpp"
#include <catedu/genobj/ground.hpp>
#include <catedu/genobj/player.hpp>
#include <catedu/genobj/road.hpp>
#include <catedu/genobj/wall.hpp>
#include <cstdio>
#include <umka_api.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

bool icon_button(UiPass &user, const char *name, const char *icon,
                 Vector4 color = {1.0, 1.0, 1.0, 1.0}, float scale = 1);

AutoLayoutElement create_main_element(UiPass &user)
{
    AutoLayoutElement element = {};
    element.position = AutoLayoutPosition::absolute;
    element.width.type = AutoLayoutDimension::pixel;
    element.width.value = sapp_widthf() / user.state->dpi_scale;
    element.height.type = AutoLayoutDimension::pixel;
    element.height.value = sapp_heightf() / user.state->dpi_scale;
    return element;
}

enum class RectSide
{
    Left,
    Right,
    Top,
    Bottom
};

bool rect_side_is_horizontal(RectSide &side)
{
    return side == RectSide::Bottom || side == RectSide::Top;
}

static const char *const NPC_PRESET_IDS[] = {
    "Mayor", "Engineer", "Botanist", "Librarian", "Baker", "Teacher"
};
static constexpr size_t NPC_PRESET_COUNT =
    sizeof(NPC_PRESET_IDS) / sizeof(NPC_PRESET_IDS[0]);

static const char *const ITEM_PRESET_IDS[] = {
    "Solar Lens", "Ancient Gear", "Water Sample", "Town Charter", "Crystal"
};
static constexpr size_t ITEM_PRESET_COUNT =
    sizeof(ITEM_PRESET_IDS) / sizeof(ITEM_PRESET_IDS[0]);

static char s_npc_id[32] = "Mayor";
static char s_item_id[32] = "Solar Lens";

// Steps `id` to the neighbouring entry in `presets`, wrapping around. An ID
// that isn't in the list steps to the first or last entry.
static void cycle_preset_id(char *id, size_t size, const char *const *presets,
                            size_t count, int step)
{
    int current = -1;
    for (size_t i = 0; i < count; i++)
    {
        if (strcmp(id, presets[i]) == 0)
        {
            current = (int)i;
        }
    }

    int n = (int)count;
    int next = current < 0 ? (step > 0 ? 0 : n - 1)
                           : ((current + step) % n + n) % n;

    strncpy(id, presets[next], size - 1);
    id[size - 1] = 0;
}

static void cycle_prop_id(char *id, size_t size, int step)
{
    cycle_preset_id(id, size, PROP_IDS, PROP_ID_COUNT, step);
}

void begin_toolbar(UiPass &user, const char *name, float align_y, float align_x)
{
    AutoLayoutElement element = create_main_element(user);
    element.align_height = align_y;
    element.align_width = align_x;
    user.begin_generic(element, {}, {});
    user.push_id(name);

    AutoLayoutElement toolbar = {};
    toolbar.layout.type = AutoLayout::row;
    toolbar.width.type = AutoLayoutDimension::autom;
    toolbar.height.type = AutoLayoutDimension::autom;
    toolbar.padding = {2, 2, 2, 2};
    toolbar.margin = {2, 2, 2, 2};
    toolbar.border = {0, 0, 0, 0};
    toolbar.align_height = 1;
    user.begin_generic(toolbar, {},
                       UiMakeBrush::make_plain_brush()
                           .squircle(0.9, 0.5)
                           .with_gradient(0x00000077, 0x00000000)
                           .build(),
                       user.state->element_storage.id());
}

void end_toolbar(UiPass &user)
{
    user.end_generic();
    user.pop_id();
    user.end_generic();
}

bool icon_button(UiPass &user, const char *name, const char *icon,
                 Vector4 color, float scale)
{
    AutoLayoutElement el = {};
    el.padding = {2, 2, 2, 2};
    el.margin = {2, 2, 2, 2};
    el.border = {1, 1, 1, 1};

    begin_button_frame(user, name, el, color, 0.5);
    img(user, icon, {scale / 1.2f, scale / 1.2f});
    return end_button_frame(user);
}

bool object_icon_button(UiPass &user, const char *name, SubEditor::Type type,
                        SubEditor::Type &current, Renderer &renderer,
                        ResourceSpec &resources)
{
    AutoLayoutElement el = {};
    el.width = {AutoLayoutDimension::pixel, 90};
    el.height = {AutoLayoutDimension::pixel, 75};
    el.align_width = 0.5;
    el.align_height = 0.5;
    el.padding = {2, 2, 10, 2};
    el.margin = {2, 2, 2, 2};
    el.border = {1, 1, 1, 1};

    UiImageId id;

    Vector4 color = {1.0, 1.0, 1.0, 1.0};
    if (current == type)
    {
        color = {0.4, 1.0, 0.4, 1.0};
    }

    begin_button_frame(user, name, el, color, 0.5);
    {
        Camera camera = Camera::init(5);
        camera.set_aspect(el.width.value / el.height.value);

        if (type == SubEditor::Type::building || type == SubEditor::Type::castle)
        {
            camera.move(0, 0, -20);
            camera.rotate_around({0, 0, 0}, 45, -45);
            camera.move(0, 0.5, 0);
        }
        else if (type == SubEditor::Type::wall)
        {
            camera.move(0, 0, -5);
            camera.rotate_around({0, 0, 0}, 45, -45);
            camera.move(0, 0.1, 0);
        }
        else
        {
            camera.move(0, 0, -10);
            camera.rotate_around({0, 0, 0}, 45, -45);
            camera.move(0, 0.1, 0);
        }

        renderer.camera = camera;
        renderer.begin_pass_offscreen(offscreen_pass_action(),
                                      offscreen_alloc(user.state->core, id));

        GeneratedObject obj;
        switch (type)
        {
        case SubEditor::Type::select:
            obj = genmesh_generate_bounds({{-1, -1}, {2, 2}},
                                          Color::hex(0x33AAFFFF));
            break;
        case SubEditor::Type::deleter:
            obj = genmesh_generate_deleter();
            break;
        case SubEditor::Type::building:
            obj = genmesh_generate_building(5);
            break;
        case SubEditor::Type::road:
            obj = genmesh_generate_road();
            break;
        case SubEditor::Type::player:
            obj = genmesh_generate_player();
            break;
        case SubEditor::Type::wall:
            obj = genmesh_generate_wall();
            break;
        case SubEditor::Type::tree:
            obj = genmesh_generate_tree();
            break;
        case SubEditor::Type::item:
            obj = genmesh_generate_item();
            break;
        case SubEditor::Type::npc:
            obj = genmesh_generate_npc();
            break;
        case SubEditor::Type::animal:
            obj = genmesh_generate_animal();
            break;
        case SubEditor::Type::water:
            obj = genmesh_generate_water();
            break;
        case SubEditor::Type::high_grass:
            obj = genmesh_generate_high_grass();
            break;
        case SubEditor::Type::prop:
            obj = genmesh_generate_prop();
            break;
        case SubEditor::Type::castle:
            obj = genmesh_generate_castle(4);
            break;
        case SubEditor::Type::bridge:
            obj = genmesh_generate_bridge();
            break;
        }
        genobj_render_object(renderer, get_genres(resources), obj,
                             Matrix4::scale(0.1f));

        renderer.end_pass();
    }

    img(user, id, {0.5, 0.5});
    label(user, name, {1.2, 1.2});
    if (end_button_frame(user))
    {
        current = type;
        return true;
    }
    return false;
}

GuiEditor GuiEditor::init(UiState *ui_state)
{
    GuiEditor result = {};
    result.ui_state = ui_state;
    result.dispatcher = WorldFile::load("assets/world.dat");
    result.editor_camera = EditorCamera::create();
    result.previous_place = result.dispatcher.world.current;
    result.script_editor = ScriptEditor::create(result.dispatcher.world.script);

    printf("Init editor\n");

    offscreen_init_targets();

    return result;
}

void show_script_panel(UiPass &user, GuiEditor &editor)
{
    AutoLayoutElement el = {};
    el.layout = {AutoLayout::row};
    el.padding = {1, 1, 1, 1};

    user.begin_generic(el, {}, {});

    editor.script_editor.show_palette(user);
    editor.script_editor.show(user, editor.dispatcher.world);

    user.end_generic();
}

void show_build_panel(UiPass &user, GuiEditor &editor, ResourceSpec &resources,
                      Renderer &renderer)
{
    struct ObjElement
    {
        const char *name;
        SubEditor::Type type;
    };

    Stack<ObjElement> elements = {};

    elements.push({"Select", SubEditor::Type::select});
    elements.push({"Delete", SubEditor::Type::deleter});

    if (editor.dispatcher.world.first != editor.dispatcher.world.current)
    {
        if (editor.sub_editor.type == SubEditor::Type::building)
        {
            editor.sub_editor.type = SubEditor::Type::wall;
        }
        elements.push({"Wall", SubEditor::Type::wall});
    }
    else
    {
        elements.push({"Building", SubEditor::Type::building});
        elements.push({"Castle", SubEditor::Type::castle});
        elements.push({"Road", SubEditor::Type::road});
        elements.push({"Bridge", SubEditor::Type::bridge});
        elements.push({"Water", SubEditor::Type::water});
        elements.push({"Tree", SubEditor::Type::tree});
        elements.push({"Grass", SubEditor::Type::high_grass});
    }

    elements.push({"Item", SubEditor::Type::item});
    
    // Character items
    elements.push({"Player", SubEditor::Type::player});
    elements.push({"NPC", SubEditor::Type::npc});
    elements.push({"Animal", SubEditor::Type::animal});
    
    // Miscellaneous
    elements.push({"Prop", SubEditor::Type::prop});

    for (int i = 0; i < elements.count / 2 + 1; i++)
    {
        AutoLayoutElement el = {};
        el.layout.type = AutoLayout::row;
        user.begin_generic(el, {}, {});
        for (int j = 0; j < 2; j++)
        {
            if (i * 2 + j >= elements.count)
            {
                break;
            }
            ObjElement el = elements[i * 2 + j];
            object_icon_button(user, el.name, el.type, editor.sub_editor.type,
                               renderer, resources);
        }
        user.end_generic();
    }

    elements.deinit();
}

void show_control_panel(UiPass &user, GuiEditor &editor,
                        ResourceSpec &resources, Renderer &renderer)
{
    SubMode nextmode = editor.sub_mode;
    begin_toolbar(user, "Panel selector", 1.0, 1.0);
    {
        AutoLayoutElement el = {};
        el.align_width = 1.0;
        user.begin_generic(el, {}, {});

        const char *lbl = "[error]";
        switch (editor.sub_mode)
        {
        case SubMode::script:
            lbl = "Script";
            break;
        case SubMode::build:
            lbl = "Build";
            break;
        }

        label(user, lbl, {1.5, 1.5}, UiMakeBrush::make_solid(0xFFFFFFFF));

        AutoLayoutElement row = {};
        row.layout.type = AutoLayout::row;
        row.align_height = 1.0;
        user.begin_generic(row, {}, {});

        auto btn = [&](const char *name, const char *img, SubMode mode) {
            if (editor.sub_mode == mode)
            {
                if (icon_button(user, name, img, {0.8, 1.0, 0.8, 1.0}, 1.2))
                {
                    nextmode = mode;
                }
            }
            else
            {
                if (icon_button(user, name, img))
                {
                    nextmode = mode;
                }
            }
        };

        btn("Script", "assets/gui/script.png", SubMode::script);
        btn("Build", "assets/gui/building.png", SubMode::build);
        user.end_generic();

        user.end_generic();
    }
    end_toolbar(user);

    AutoLayoutElement parent = {};
    parent.align_width = 1.0;
    parent.width = {AutoLayoutDimension::pixel,
                    sapp_widthf() / user.state->dpi_scale};
    user.begin_generic(parent, {}, {});

    AutoLayoutElement element = {};
    element.clip = true;
    element.padding = {2, 2, 2, 2};
    element.width = {AutoLayoutDimension::pixel, 202};
    if (editor.sub_mode == SubMode::script)
    {
        element.width = {AutoLayoutDimension::pixel, 202 * 2 + 2};
    }

    element.height = {AutoLayoutDimension::pixel,
                      (sapp_heightf() - 100) / user.state->dpi_scale};
    user.state->element_storage.push("Left Panel", {});
    element.scroll = user.state->element_storage.value()->scroll;
    user.begin_generic(element, {},
                       UiMakeBrush::make_plain_brush()
                           .squircle(0.8, 0.9)
                           .with_gradient(0x00002200, 0x00000077)
                           .build(),
                       user.state->element_storage.id(), 1, true);

    if (editor.dispatcher.world.current != editor.dispatcher.world.first)
    {
        if (button(user, "Back outside"))
        {
            editor.dispatcher.world.current = editor.dispatcher.world.first;
            editor.dispatcher.world.script->acquire_start_event();
        }
    }

    switch (editor.sub_mode)
    {
    case SubMode::script:
        show_script_panel(user, editor);
        break;
    case SubMode::build:
        show_build_panel(user, editor, resources, renderer);
        break;
    }

    if (user.hovered())
    {
        user.state->element_storage.value()->scroll.y +=
            user.state->input.mouse_wheel * 20;

        if (user.state->element_storage.value()->scroll.y > 0)
        {
            user.state->element_storage.value()->scroll.y = 0;
        }
        if (user.state->element_storage.value()->scroll.y < -600)
        {
            user.state->element_storage.value()->scroll.y = -600;
        }
    }

    user.end_generic();
    user.state->element_storage.pop();
    user.end_generic();

    editor.sub_mode = nextmode;
}

#define GLTF_EXPORT_PATH "assets/world.glb"

static void export_world(GuiEditor &editor, ResourceSpec &resources)
{
    bool ok = export_world_gltf(GLTF_EXPORT_PATH, editor.dispatcher.world,
                                get_genres(resources));
    editor.export_status = ok ? ExportStatus::succeeded : ExportStatus::failed;
#ifdef __EMSCRIPTEN__
    if (ok)
    {
        EM_ASM({
            if (window.educoreDownloadFile)
            {
                window.educoreDownloadFile('/assets/world.glb', 'world.glb',
                                           'model/gltf-binary');
            }
        });
    }
#endif
}

void show_popups(UiPass &user, GuiEditor &editor, bool &return_back)
{
    if (editor.export_status != ExportStatus::none)
    {
        bool ok = editor.export_status == ExportStatus::succeeded;
        const char *options[] = {"Ok", NULL};
        if (msgbox(user, "Export to glTF",
                   ok ? "The world was exported to " GLTF_EXPORT_PATH
                      : "Failed to write " GLTF_EXPORT_PATH,
                   ok ? MsgBoxType::Info : MsgBoxType::Error, options) == 0)
        {
            editor.export_status = ExportStatus::none;
        }
    }

    if (editor.exit_requested)
    {
        const char *options[] = {"Yes", "No", NULL};
        switch (msgbox(user, "Exit requested",
                       "Are you sure you want to exit?\nAll unsaved changes "
                       "will be lost.",
                       MsgBoxType::Warning, options))
        {
        case 0:
            editor.exit_requested = false;
            editor.dispatcher.dirty = false;
            sapp_request_quit();
            break;
        case 1:
            editor.exit_requested = false;
            break;
        }
    }

    if (editor.playtest_no_player)
    {
        return_back = false;
        const char *options[] = {"Ok", NULL};
        switch (msgbox(user, "Error", "Add a player to the scene",
                       MsgBoxType::Error, options))
        {
        case 0:
            editor.playtest_no_player = false;
            break;
        }
    }

    if (return_back)
        editor.tried_to_return_back = true;

    if (editor.tried_to_return_back && editor.dispatcher.dirty)
    {
        return_back = false;
        const char *options[] = {"Yes", "No", NULL};
        switch (msgbox(user, "Return to main menu",
                       "Are you sure you want to return to the main menu?\nAll "
                       "unsaved changes will be lost.",
                       MsgBoxType::Warning, options))
        {
        case 0:
            return_back = true;
            editor.dispatcher.dirty = false;
            break;
        case 1:
            editor.tried_to_return_back = false;
            break;
        }
    }
}

void show_editor_controls(UiPass &user, GuiEditor &editor,
                          ResourceSpec &resources, bool &return_back)
{
    begin_toolbar(user, "Controls", 1.0, 0.0);

    if (!editor.playtesting)
    {
        if (icon_button(user, "Playtest", "assets/gui/play.png", {1, 1, 1, 1},
                        1.1))
        {
            editor.playtesting = true;
            editor.playtest = Playtest::create(editor.dispatcher.world.clone());
            // FIXME: There's probably better ways to handle this
            if (editor.playtest.player == NULL_ID)
            {
                editor.playtest.destroy();
                editor.playtesting = false;
                editor.playtest_no_player = true;
            }
        }

        if (icon_button(user, "Undo", "assets/gui/undo.png"))
        {
            editor.dispatcher.undo();
        }

        if (icon_button(user, "Redo", "assets/gui/redo.png"))
        {
            editor.dispatcher.redo();
        }

        if (icon_button(user, "Home", "assets/gui/home.png"))
        {
            return_back = true;
        }

        Vector4 color = {1.0, 1.0, 1.0, 1.0};
        if (editor.dispatcher.dirty)
        {
            color = {1.0, 0.8, 0.8, 1.0};
        }

        if (icon_button(user, "Save", "assets/gui/save.png", color))
        {
            WorldFile::save("assets/world.dat", editor.dispatcher);
            WorldFile::export_json("assets/world.json", editor.dispatcher);
        }

        if (icon_button(user, "Export", "assets/gui/export.png"))
        {
            export_world(editor, resources);
        }

        if (icon_button(user, "Sample", "assets/gui/home.png"))
        {
            editor.dispatcher.destroy();
            editor.dispatcher = generate_sample_world();
            editor.previous_place = editor.dispatcher.world.current;
            editor.script_editor = ScriptEditor::create(editor.dispatcher.world.script);
        }
    }
    else
    {
        if (icon_button(user, "Stop Playtest", "assets/gui/stop.png",
                        {1, 1, 1, 1}, 1.1))
        {
            // TODO: Find a better way of handling playtest memory.
            if (Object *closeup = editor.playtest.closeup_object())
            {
                editor.editor_camera.lockin(
                    {closeup->x, 0, closeup->y},
                    editor.dispatcher.world.current->interior ? 180.0f : 0);
            }
            editor.playtesting = false;
            editor.playtest.destroy();
            editor.playtest = {};
        }
    }

    end_toolbar(user);
}

static void show_subeditor_preset_toolbar(UiPass &user, SubEditor &sub_editor)
{
    if (sub_editor.type == SubEditor::Type::prop)
    {
        begin_toolbar(user, "Prop Settings", 1.0, 0.5);
        if (button(user, "<"))
        {
            cycle_prop_id(sub_editor.edit_basic.prop_id,
                          sizeof(sub_editor.edit_basic.prop_id), -1);
        }
        if (button(user, ">"))
        {
            cycle_prop_id(sub_editor.edit_basic.prop_id,
                          sizeof(sub_editor.edit_basic.prop_id), 1);
        }
        label(user, "Prop [Q/E]:", {1.2, 1.2},
              UiMakeBrush::make_solid(0xFFFFFFFF));
        input(user, "prop_id_input", sub_editor.edit_basic.prop_id,
              sizeof(sub_editor.edit_basic.prop_id));
        end_toolbar(user);
    }
    else if (sub_editor.type == SubEditor::Type::npc)
    {
        begin_toolbar(user, "NPC Settings", 1.0, 0.5);
        if (button(user, "<"))
        {
            cycle_preset_id(s_npc_id, sizeof(s_npc_id), NPC_PRESET_IDS,
                            NPC_PRESET_COUNT, -1);
        }
        if (button(user, ">"))
        {
            cycle_preset_id(s_npc_id, sizeof(s_npc_id), NPC_PRESET_IDS,
                            NPC_PRESET_COUNT, 1);
        }
        label(user, "NPC [Q/E]:", {1.2, 1.2},
              UiMakeBrush::make_solid(0xFFFFFFFF));
        input(user, "npc_id_input", s_npc_id, sizeof(s_npc_id));
        end_toolbar(user);
    }
    else if (sub_editor.type == SubEditor::Type::item)
    {
        begin_toolbar(user, "Item Settings", 1.0, 0.5);
        if (button(user, "<"))
        {
            cycle_preset_id(s_item_id, sizeof(s_item_id), ITEM_PRESET_IDS,
                            ITEM_PRESET_COUNT, -1);
        }
        if (button(user, ">"))
        {
            cycle_preset_id(s_item_id, sizeof(s_item_id), ITEM_PRESET_IDS,
                            ITEM_PRESET_COUNT, 1);
        }
        label(user, "Item [Q/E]:", {1.2, 1.2},
              UiMakeBrush::make_solid(0xFFFFFFFF));
        input(user, "item_id_input", s_item_id, sizeof(s_item_id));
        end_toolbar(user);
    }
}

// Shows what the select tool has selected, with actions for it.
static void show_selection_toolbar(UiPass &user, GuiEditor &editor)
{
    EditSelect &sel = editor.sub_editor.edit_select;
    Dispatcher &disp = editor.dispatcher;
    Object *obj = sel.selected(disp);
    if (!obj)
    {
        return;
    }

    begin_toolbar(user, "Selection", 1.0, 0.5);

    char text[64];
    snprintf(text, sizeof(text), "Selected: %s", object_type_name(obj->type));
    label(user, text, {1.2, 1.2}, UiMakeBrush::make_solid(0xFFFFFFFF));

    if (obj->type == Object::Type::npc || obj->type == Object::Type::item ||
        obj->type == Object::Type::prop)
    {
        input(user, "selected_id_input", obj->id, sizeof(obj->id));
    }

    if (obj->type == Object::Type::building)
    {
        // Goes through the looks that have a name, and then back to a plain one.
        size_t style = 0;
        while (style < BUILDING_ID_COUNT &&
               strcmp(obj->id, BUILDING_IDS[style]) != 0)
        {
            style++;
        }
        snprintf(text, sizeof(text), "Style: %s",
                 style < BUILDING_ID_COUNT ? BUILDING_IDS[style] : "house");
        if (button(user, text))
        {
            size_t next = (style + 1) % (BUILDING_ID_COUNT + 1);
            strcpy(obj->id,
                   next < BUILDING_ID_COUNT ? BUILDING_IDS[next] : "");
            disp.dirty = true;
        }
    }

    if (obj->type == Object::Type::building ||
        obj->type == Object::Type::castle)
    {
        if (button(user, "Enter"))
        {
            sel.deselect();
            disp.enter_place(obj);
            disp.world.script->acquire_place_event(obj->place);
        }
    }

    if (button(user, "Delete"))
    {
        disp.remove_object(obj);
        sel.deselect();
    }

    end_toolbar(user);
}

void handle_shortcuts(GuiEditor &editor, Input &input, ResourceSpec &resources)
{
    if (input.shortcut(MOD_CTRL, SAPP_KEYCODE_S))
    {
        WorldFile::save("assets/world.dat", editor.dispatcher);
        WorldFile::export_json("assets/world.json", editor.dispatcher);
    }

    if (input.shortcut(MOD_CTRL, SAPP_KEYCODE_E))
    {
        export_world(editor, resources);
    }

    if (input.shortcut(MOD_CTRL, SAPP_KEYCODE_Z))
    {
        editor.dispatcher.undo();
    }

    if (input.shortcut(MOD_CTRL, SAPP_KEYCODE_Y))
    {
        editor.dispatcher.redo();
    }

    if (!editor.playtesting && editor.sub_mode == SubMode::build &&
        editor.ui_state &&
        editor.ui_state->interaction_table.focused == NULL_ID)
    {
        if (editor.sub_editor.type == SubEditor::Type::select)
        {
            EditSelect &sel = editor.sub_editor.edit_select;
            if (input.k[SAPP_KEYCODE_ESCAPE].pressed)
            {
                sel.deselect();
            }
            if (input.k[SAPP_KEYCODE_DELETE].pressed ||
                input.k[SAPP_KEYCODE_BACKSPACE].pressed)
            {
                if (Object *obj = sel.selected(editor.dispatcher))
                {
                    editor.dispatcher.remove_object(obj);
                    sel.deselect();
                }
            }
        }

        int cycle_step = (input.k[SAPP_KEYCODE_E].pressed ? 1 : 0) -
                         (input.k[SAPP_KEYCODE_Q].pressed ? 1 : 0);
        if (cycle_step != 0)
        {
            if (editor.sub_editor.type == SubEditor::Type::prop)
            {
                cycle_prop_id(editor.sub_editor.edit_basic.prop_id,
                              sizeof(editor.sub_editor.edit_basic.prop_id),
                              cycle_step);
            }
            else if (editor.sub_editor.type == SubEditor::Type::npc)
            {
                cycle_preset_id(s_npc_id, sizeof(s_npc_id), NPC_PRESET_IDS,
                                NPC_PRESET_COUNT, cycle_step);
            }
            else if (editor.sub_editor.type == SubEditor::Type::item)
            {
                cycle_preset_id(s_item_id, sizeof(s_item_id), ITEM_PRESET_IDS,
                                ITEM_PRESET_COUNT, cycle_step);
            }
        }
    }
}

void render_physics_boxes(Renderer &renderer, PhysicsWorld &world,
                          ResourceSpec &resources)
{
    Model *hitbox =
        &resources.models.get(resources.find_model_by_name("hitbox"))->model;

    for (auto [id, body] : iter(world.bodies))
    {
        Params vs_params;
        vs_params.model =
            Matrix4::translate({body.area.pos.x + body.area.siz.x / 2.0f, 0,
                                body.area.pos.y + body.area.siz.y / 2.0f}) *
            Matrix4::scale_v({body.area.siz.x, 1.0f, body.area.siz.y});
        vs_params.lightness = 1.0f;
        vs_params.color_mul = {1.0f, 1.0f, 1.0f, 1.0f};
        renderer.render_model(*hitbox, vs_params);
    }
}

void show_editor_ui(GuiEditor &editor, UiPass &user, ResourceSpec &resources,
                    Renderer &renderer, Input &input, bool &return_back,
                    GuiTransition &transition)
{
    renderer.camera = editor.editor_camera.cam;
    renderer.begin_pass();

    GenResources gen_resources = get_genres(resources);

    if (user.actively_hovered() && !editor.playtesting &&
        editor.sub_mode != SubMode::script)
    {
        sapp_lock_mouse(input.k[INPUT_MB_MIDDLE].held);
        if (input.k[INPUT_MB_MIDDLE].held)
        {
            editor.editor_camera.handle_controls(input);
        }
        else
        {
            editor.sub_editor.update(editor.dispatcher, input,
                                     editor.editor_camera.cam,
                                     {sapp_widthf(), sapp_heightf()});
            editor.sub_editor.render(user, renderer, editor.dispatcher,
                                     gen_resources);
            editor.editor_camera.handle_controls(input);
        }
    }
    editor.editor_camera.update({sapp_width(), sapp_height()});

    if (editor.playtesting)
    {
        input.mouse_wheel = 0;
        editor.playtest.update(user, input, editor.editor_camera, transition);
        editor.editor_camera.handle_controls(input);
    }

    if (editor.previous_place != editor.dispatcher.world.current)
    {
        if (editor.dispatcher.world.current == editor.dispatcher.world.first)
        {
            editor.script_editor.current =
                editor.dispatcher.world.script->acquire_start_event();
        }
        else
        {
            editor.script_editor.current =
                editor.dispatcher.world.script->acquire_place_event(
                    editor.dispatcher.world.current);
        }

        transition.begin();
    }

    Place *place = (transition.going() && !editor.playtesting)
                       ? editor.previous_place
                       : (!editor.playtesting ? editor.dispatcher.world.current
                                              : editor.playtest.world.current);

    World &shown_world =
        editor.playtesting ? editor.playtest.world : editor.dispatcher.world;
    GeneratedObject parts = {};
    bool has_parts =
        editor.playtesting && editor.playtest.closeup_parts(parts);
    render_place(*place, renderer, resources, shown_world.time_of_day,
                 editor.playtesting ? editor.playtest.closeup_object()
                                    : nullptr,
                 has_parts ? &parts : nullptr);

    renderer.end_pass();

    if (!editor.playtesting)
    {
        show_control_panel(user, editor, resources, renderer);
        if (editor.sub_mode == SubMode::build)
        {
            show_subeditor_preset_toolbar(user, editor.sub_editor);
            if (editor.sub_editor.type == SubEditor::Type::select)
            {
                show_selection_toolbar(user, editor);
            }
        }
    }

    show_editor_controls(user, editor, resources, return_back);

    handle_shortcuts(editor, input, resources);
}

bool show_main_editor(GuiEditor &editor, UiPass &user, ResourceSpec &resources,
                      Renderer &renderer, Input &input,
                      GuiTransition &transition)
{
    AutoLayoutElement element = create_main_element(user);
    user.state->element_storage.push("Main", {});
    user.begin_generic(element, {}, {}, user.state->element_storage.id());

    bool return_back = false;
    show_editor_ui(editor, user, resources, renderer, input, return_back,
                   transition);
    user.end_generic();
    user.state->element_storage.pop();

    return return_back;
}

bool GuiEditor::show(UiPass &user, GuiTransition &transition,
                     Renderer &renderer, ResourceSpec &resources)
{
    offscreen_clear();

    bool return_back = show_main_editor(*this, user, resources, renderer,
                                        user.state->input, transition);

    if (this->previous_place != this->dispatcher.world.current)
    {
        transition.begin();
    }

    if (transition.switching() && !this->playtesting)
    {
        this->previous_place = this->dispatcher.world.current;
        float angle = 0;
        if (this->dispatcher.world.current->interior)
        {
            angle = 180.0f;
        }
        this->editor_camera.lockin({0, 0, 0}, angle);
        std::swap(this->previous_place, this->dispatcher.world.current);
    }

    show_popups(user, *this, return_back);

    if (return_back)
    {
        transition.begin();
        this->returning_back = true;
        return_back = false;
    }

    if (this->returning_back && transition.switching())
    {
        return_back = true;
    }

    return return_back;
}

void GuiEditor::deinit()
{
    if (playtesting)
    {
        playtest.destroy();
    }
    offscreen_deinit_targets(this->ui_state->core);
    dispatcher.destroy();
}

void SubEditor::update(Dispatcher &disp, Input &input, Camera &camera,
                       Vector2 viewport)
{
    switch (type)
    {
    case Type::select:
        edit_select.update(disp, input, camera, viewport);
        break;
    case Type::deleter:
        edit_delete.update(disp, input, camera, viewport);
        break;
    case Type::building:
        edit_building.update(disp, input, camera, viewport);
        break;
    case Type::road:
        edit_line.update(disp, input, camera, viewport, Object::Type::road);
        break;
    case Type::wall:
        edit_line.update(disp, input, camera, viewport, Object::Type::wall);
        break;
    case Type::player:
        edit_basic.update(disp, input, camera, viewport, Object::Type::player);
        break;
    case Type::tree:
        edit_basic.update(disp, input, camera, viewport, Object::Type::tree);
        break;
    case Type::item: {
        EditOp *prev_op = disp.current;
        edit_basic.update(disp, input, camera, viewport, Object::Type::item);
        if (disp.current != prev_op && disp.current &&
            disp.current->type == EditOp::Type::place)
        {
            strncpy(disp.current->object.id, s_item_id,
                    sizeof(disp.current->object.id) - 1);
            disp.current->object.id[sizeof(disp.current->object.id) - 1] = 0;
            if (Object *placed = disp.world.current->get_object_at(
                    (int)disp.current->object.x, (int)disp.current->object.y,
                    Object::Type::item))
            {
                strncpy(placed->id, s_item_id, sizeof(placed->id) - 1);
                placed->id[sizeof(placed->id) - 1] = 0;
            }
        }
        break;
    }
    case Type::npc: {
        EditOp *prev_op = disp.current;
        edit_basic.update(disp, input, camera, viewport, Object::Type::npc);
        if (disp.current != prev_op && disp.current &&
            disp.current->type == EditOp::Type::place)
        {
            strncpy(disp.current->object.id, s_npc_id,
                    sizeof(disp.current->object.id) - 1);
            disp.current->object.id[sizeof(disp.current->object.id) - 1] = 0;
            if (Object *placed = disp.world.current->get_object_at(
                    (int)disp.current->object.x, (int)disp.current->object.y,
                    Object::Type::npc))
            {
                strncpy(placed->id, s_npc_id, sizeof(placed->id) - 1);
                placed->id[sizeof(placed->id) - 1] = 0;
            }
        }
        break;
    }
    case Type::animal:
        edit_basic.update(disp, input, camera, viewport, Object::Type::animal);
        break;
    case Type::water:
        edit_line.update(disp, input, camera, viewport, Object::Type::water);
        break;
    case Type::high_grass:
        edit_line.update(disp, input, camera, viewport, Object::Type::high_grass);
        break;
    case Type::prop:
        edit_basic.update(disp, input, camera, viewport, Object::Type::prop);
        break;
    case Type::castle:
        edit_building.update(disp, input, camera, viewport, Object::Type::castle);
        break;
    case Type::bridge:
        edit_line.update(disp, input, camera, viewport, Object::Type::bridge);
        break;
    }
}

void SubEditor::render(UiPass &user, Renderer &renderer, Dispatcher &disp,
                       GenResources &gen_resources)
{
    (void)user;
    switch (type)
    {
    case Type::select:
        edit_select.render(renderer, disp, gen_resources);
        break;
    case Type::deleter:
        edit_delete.render(renderer, gen_resources);
        break;
    case Type::building:
        edit_building.render(renderer, gen_resources);
        break;
    case Type::road:
        edit_line.render(renderer, disp, gen_resources, Object::Type::road);
        break;
    case Type::wall:
        edit_line.render(renderer, disp, gen_resources, Object::Type::wall);
        break;
    case Type::player:
        edit_basic.render(renderer, gen_resources, Object::Type::player);
        break;
    case Type::tree:
        edit_basic.render(renderer, gen_resources, Object::Type::tree);
        break;
    case Type::item:
        edit_basic.render(renderer, gen_resources, Object::Type::item);
        break;
    case Type::npc:
        edit_basic.render(renderer, gen_resources, Object::Type::npc);
        break;
    case Type::animal:
        edit_basic.render(renderer, gen_resources, Object::Type::animal);
        break;
    case Type::water:
        edit_line.render(renderer, disp, gen_resources, Object::Type::water);
        break;
    case Type::high_grass:
        edit_line.render(renderer, disp, gen_resources, Object::Type::high_grass);
        break;
    case Type::prop:
        edit_basic.render(renderer, gen_resources, Object::Type::prop);
        break;
    case Type::castle:
        edit_building.render(renderer, gen_resources, Object::Type::castle);
        break;
    case Type::bridge:
        edit_line.render(renderer, disp, gen_resources, Object::Type::bridge);
        break;
    }
}
