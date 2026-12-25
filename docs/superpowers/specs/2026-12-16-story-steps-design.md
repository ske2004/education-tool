# Story steps: one place to see and wire up a story's flow

Status: draft, 2026-12-16. Godot editor (`godot/`), branch `godot-story-engine`.

## Why

Teachers author stories in the Godot editor. A story's flow is spread across
characters: a choice in one character's dialogue **sets** a fact (a free-text
name like `learned_cycle`), and lines or choices in other characters
**require** that fact or are hidden **unless** it's missing. Teachers get lost
tracking these facts: they invent names, have to remember and retype them
exactly, and can't see in one place what leads to what.

Johannes (teammate) suggested building the flow in one shared panel, along the
lines of Unreal Blueprints ("pick up this item, THEN unlock dialogue option X
for character Y"). We chose a simpler shape for teachers: an ordered list of
named **story steps**.

## Goals

- One panel shows the whole story as an ordered list of steps with
  plain-language names ("Learns about the water cycle").
- For each step, the panel shows what completes it and what it unlocks or
  hides, each linking to the line or choice involved.
- Teachers never type a fact name. Choices and conditions pick a step from a
  dropdown; a new step can be created from that dropdown by giving it a name.
- Existing story files keep loading and playing exactly as before.

## Non-goals

- A node graph or wiring canvas. (A read-only map over the same steps may come
  later; not part of this.)
- Moving dialogue out of characters. Dialogue is still written per character.
- Multiple conditions per line or choice (AND/OR). Conditions stay a single
  step or item, as today.
- Step order enforcing anything in play. Order is for the teacher's overview
  only.

## Anti-goals

- Anything that makes a teacher understand ids, slugs or "facts" to use it.
- Breaking or silently rewriting the meaning of existing stories.

## Constraints

- Story files are plain JSON dictionaries normalized by `StoryData.normalized()`
  (`godot/scripts/story.gd`); the rest of the code assumes normalized data.
- Play logic is in `godot/scripts/story_state.gd`: `has(fact)` is true if the
  student carries an item with that id or a flag with that name is set.
- Conditions (`requires`, `unless`) can name an item id or a fact. That stays.
- The editor has undo/redo, which snapshots the story dictionary; new edits
  must go through the existing `_changed` / `_setter` / `_record` path.
- Headless tests live in `godot/tests/run_tests.gd` and must keep passing.

## Approaches considered

1. **Story steps list (chosen).** A panel listing named, ordered steps built on
   the existing fact mechanism. Fits how teachers think about a lesson, works
   with existing files. Branching plots read as a list with notes, not a picture.
2. **Generated story map.** Auto-laid-out graph of characters, items and facts
   drawn from the existing data. Gives an overview but auto-layout is fiddly,
   and teachers still wire links on each character.
3. **Full Blueprint editor.** Graph becomes the story's source of truth. Most
   flexible, but by far the biggest build, needs a new format and migration,
   and a blank wiring canvas is where teachers get lost.

Chosen: 1, because the teachers' problem is tracking fact names, not missing a
graph. 2 can be layered on later.

## Design

### Data

- New top-level list `story["steps"]`, ordered: `[{"id": "learned_cycle",
  "name": "Learns about the water cycle"}]`.
- A step's `id` is the fact string used in `sets`, `requires` and `unless`, so
  play logic is unchanged. The `id` never changes after creation; renaming a
  step only changes `name`.
- New step ids come from the name and must be unique across **both steps and
  items**, because `StoryState.has()` treats item ids and facts alike (a step
  `map` would count as done when the student picks up an item `map`). Add a
  helper for this; new item ids get the same check so a later item can't take
  a step's id.
- **Normalization:** any fact used in a choice's `sets` that isn't an item id
  and has no step gets a step appended, named by turning the id into words
  (`learned_cycle` → "Learned cycle"). Existing order is kept; new ones go at
  the end in the order they're first found. This is how old files get steps.
  Only `sets` creates steps: a `requires`/`unless` naming something that
  doesn't exist (a typo, or a deleted item) stays a broken reference and the
  check list keeps reporting it, so deleting an item never makes it reappear
  as a step.
- A `sets` that names an item id (possible in old files) is left alone. The
  "Completes step" dropdown shows it as "(unknown: <id>)" so it isn't silently
  lost.
- Saved files include `steps`. Files without it still load (normalization
  fills it).

### The Story steps panel

- New entry **Story steps** in the left outline, in the STORY section under the
  story title. Selecting it (new selection kind `"steps"`) shows the panel in
  the right-hand inspector.
- The panel lists steps in order. Each step card shows:
  - its name, editable inline;
  - **Done when:** each choice whose `sets` is this step, as
    "<Character>: “<choice text>”"; clicking it selects that character and
    scrolls to / highlights that line;
  - **Unlocks:** each line or choice whose `requires` is this step, same format;
  - **Hides:** each line or choice whose `unless` is this step, same format;
  - a warning note if nothing completes it ("Nothing completes this step yet").
  - buttons: move up, move down, delete.
- **Add step** at the bottom: creates a step named "New step", focused for
  renaming.
- **Delete step:** if anything uses it, ask for confirmation ("3 lines and
  choices use this step. Remove it from them?"), then clear those references
  and remove the step. Undoable like any other edit.

### Character dialogue inspector

- "Sets the fact" (free text) becomes **Completes step**: a dropdown of steps
  plus "(nothing)" and "+ New step…". Choosing "+ New step…" asks for a name,
  creates the step at the end and selects it.
- "Only if they have" / "Not if they have" dropdowns list items by name, then
  steps by name ("step: Learns about the water cycle") instead of
  `the fact "learned_cycle"`. They also get "+ New step…".
- Each of these dropdowns shows a small "→" link next to it that opens the
  Story steps panel with that step highlighted.

### Check list

- Replace "nothing gives or sets \"x\"" with step names where x is a step:
  "Mayor, line 3: nothing completes the step “Learns about the water cycle”."
- New warning per step that nothing completes. Unused steps (nothing requires,
  hides or completes them) get no warning; they're harmless.

### Play

- No change. Steps are facts; `StoryState` already handles them.

## Decided by the user

- Approach 1 (steps list) over a node graph, because teachers are the main
  authors and their pain is tracking facts across characters.

## My calls (open to correction)

- Steps are a view over facts, not a new mechanism, so old stories need no
  conversion step beyond normalization.
- Order is for display only.
- Step and item ids share one namespace and are kept unique across both.
- Only `sets` creates steps during normalization; dangling conditions stay
  reported as problems.
- Picking up an item is not a step; items already work directly as conditions
  and appear by name in the condition dropdowns.
- The panel lives in the right-hand inspector rather than a new screen, to
  match how every other part of the story is edited.

## Left to the builder

- Exact widget layout and styling (follow `ui_theme.gd` and existing inspector
  helpers like `_section`, `_grid_row`, `_option`).
- How "scroll to the line" is done in the character inspector.
- How the "+ New step…" name prompt is shown (inline field or small dialog).
- Test coverage, at least: normalization creates steps for old files;
  renaming a step doesn't change references; deleting a used step clears
  references and undoes cleanly; the sample story still walks through to its
  ending.
