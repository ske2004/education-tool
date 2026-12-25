# Story Steps Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give teachers one "Story steps" panel that names, orders and links the facts that drive a story, and replace free-text fact names in the dialogue editor with step dropdowns.

**Architecture:** Steps are a named, ordered list (`story["steps"]`) over the existing fact mechanism; a step's `id` is the fact string used by `sets`/`requires`/`unless`, so play logic is untouched. Data helpers go in `story.gd`; the panel and dropdowns go in `editor_mode.gd`, using its existing inspector helpers and undo path.

**Tech Stack:** Godot 4.7, GDScript. Headless tests in `godot/tests/run_tests.gd`.

**Spec:** `docs/superpowers/specs/2026-12-16-story-steps-design.md`

## Global Constraints

- Work in the worktree `/home/matej/.gitbutler-worktrees/eduarts/godot-story-engine`, branch `godot-story-engine`. Commit with `but commit -m "<msg>"` from that directory (no `-b`). End commit messages with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Test command (from the worktree root): `godot --headless --path godot -s res://tests/run_tests.gd`. Pass = last line `N checks, 0 failed`. The "Decompression failed" error printed by `test_story_links_round_trip` is expected.
- New tests are added to the synchronous list in `_run()` unless they `await`; awaiting ones go in the `current = ...; await ...` chain before the final print.
- Play logic (`story_state.gd`) does not change.
- Step `id` never changes after creation; renaming changes only `name`.
- Step ids and item ids must be unique across both lists.
- Normalization creates steps only from choices' `sets`, never from `requires`/`unless`, and never for an id that is an item.
- Every editor change goes through `_changed(...)` so undo/redo snapshots it.
- Teacher-facing copy (exact): "Story steps", "Done when:", "Unlocks:", "Hides:", "Nothing completes this step yet", "Add step", "New step", "Completes step", "+ New step…", "(nothing)", "step: <name>", "(unknown: <id>)", delete prompt "%d lines and choices use this step. Remove it from them?", problem "<where>: nothing completes the step “<name>”." and "Nothing completes the step “<name>” yet."

## Review Focus

- Old story file with no `steps` key and facts in `sets`: loads, gets steps, plays unchanged → covered in Task 1 (`test_steps_from_old_file`), plus sample walkthrough still passes.
- Step created with a name that slugs to an existing item id (e.g. "Cloud notebook" vs item `cloud_notebook`, or "Notebook" vs `notebook`): gets a distinct id → Task 1 (`test_step_ids_avoid_items`).
- Deleting an item that a condition still references does not create a step; the check list still reports it → Task 1 (`test_deleted_item_does_not_become_step`).
- Deleting a used step, then Undo: references and the step come back → Task 3 (`test_editor_delete_step_and_undo`).
- Renaming a step keeps every `sets`/`requires`/`unless` pointing at it → Task 3 (`test_editor_rename_step_keeps_links`).

---

### Task 1: Step data in `story.gd`

**Files:**
- Modify: `godot/scripts/story.gd` (`normalized`, `new_id` area, `problems`)
- Modify: `godot/scripts/editor_mode.gd` (item creation in `_click`: use `new_fact_id`)
- Test: `godot/tests/run_tests.gd`

**Interfaces:**
- Produces (all `static` in `story.gd`):
  - `new_fact_id(story: Dictionary, name: String) -> String` — slug of `name`, suffixed `_2`, `_3`… until it matches no step id and no item id.
  - `fill_step(step: Dictionary) -> void` — ensures `id` and `name` strings.
  - `step_name(story: Dictionary, id: String) -> String` — the step's name, or "" if no such step.
  - `step_uses(story: Dictionary, id: String) -> Dictionary` — `{"sets": [], "requires": [], "unless": []}`, each an Array of `{"character": String, "line": int, "choice": int}` (`choice` is -1 for a line-level condition).
  - `humanize(id: String) -> String` — `"learned_cycle"` → `"Learned cycle"`.
- `normalized()` fills `s["steps"]` and appends missing steps per the constraints.

- [ ] **Step 1: Write failing tests**

```gdscript
func test_steps_from_old_file() -> void:
	var s := sample()  # water_cycle.json has no "steps"
	check(not StoryData.find(s, "steps", "learned_cycle").is_empty(), "a fact in sets becomes a step")
	check(StoryData.step_name(s, "learned_cycle") == "Learned cycle", "old facts get readable names")
	var again := StoryData.normalized(s)
	check(again["steps"].size() == s["steps"].size(), "normalizing twice adds nothing")

func test_step_ids_avoid_items() -> void:
	var s := sample()
	var id := StoryData.new_fact_id(s, "Notebook")  # item id "notebook" exists
	check(id != "notebook" and StoryData.find(s, "items", id).is_empty(), "a step can't take an item's id")
	s["steps"].append({"id": id, "name": "Notebook"})
	check(StoryData.new_fact_id(s, "Notebook") != id, "or another step's id")

func test_deleted_item_does_not_become_step() -> void:
	var s := sample()
	s["items"].clear()
	s = StoryData.normalized(s)
	check(StoryData.find(s, "steps", "notebook").is_empty(), "a deleted item doesn't come back as a step")
	check(StoryData.problems(s).any(func(p): return "notebook" in p), "the broken reference is still reported")

func test_step_uses_and_problems() -> void:
	var s := sample()
	var uses := StoryData.step_uses(s, "learned_cycle")
	check(uses["sets"].size() >= 1 and uses["requires"].size() >= 1, "uses lists who completes and who needs a step")
	s["steps"].append({"id": "orphan", "name": "Finds the key"})
	check(StoryData.problems(s).has("Nothing completes the step “Finds the key” yet."), "an uncompleted step is reported")
```

(Adjust the `"notebook"` reference check if the sample uses a different item id in a condition; pick one that appears in a `requires`/`unless`/`gives`.)

- [ ] **Step 2: Run tests, expect failures** (unknown functions / missing steps).
- [ ] **Step 3: Implement** the Interfaces above. In `problems()`, when a missing `requires`/`unless` value is a step id, word it as "<where>: nothing completes the step “<name>”."; add the per-step "Nothing completes the step “<name>” yet." when `step_uses(...).sets` is empty. In `_click`'s "item" branch, use `new_fact_id` for the new item's id.
- [ ] **Step 4: Run tests, expect `0 failed`.**
- [ ] **Step 5: Commit** — "Add story steps to the story data".

### Task 2: Step dropdowns in the dialogue editor

**Files:**
- Modify: `godot/scripts/editor_mode.gd` (`_line_panel`, `_choice_panel`, `_fact_options`)
- Test: `godot/tests/run_tests.gd`

**Interfaces:**
- Consumes: `new_fact_id`, `step_name`, `find(story, "steps", id)` from Task 1.
- Produces:
  - `_fact_options() -> Array` — `[["", "(nothing)"]]`, then items `[id, name]`, then steps `[id, "step: " + name]`, then `["+new", "+ New step…"]`. If the current value is none of these, the caller adds `[value, "(unknown: value)"]`.
  - `_step_options(current: String) -> Array` — `(nothing)`, steps `[id, name]`, `+ New step…`, plus the unknown entry when needed.
  - `_new_step(name: String) -> String` — appends `{"id": new_fact_id(story, name), "name": name}` to `story["steps"]`, calls `_changed(false, true, true)`, returns the id.
- "Sets the fact" line edit becomes `_grid_row(details, "Completes step", _option(_step_options(...), ...))`. Picking `"+new"` prompts for a name (builder's choice of inline field or small dialog) then sets the field to `_new_step(name)`.
- Each step-valued dropdown gets a small "→" button calling `_select("steps", id)` (Task 3 makes that show the panel; until then it just selects).

- [ ] **Step 1: Failing test**

```gdscript
func test_editor_step_dropdowns() -> void:
	var editor = StoryEditor.new()
	root.add_child(editor)
	editor.load_story(sample(), SAMPLE)
	await _frames(2)
	var labels: Array = editor._fact_options().map(func(o): return o[1])
	check(labels.has("step: Learned cycle"), "conditions list steps by name")
	check(not labels.any(func(l): return "the fact" in l), "no raw fact names")
	var id: String = editor._new_step("Finds the key")
	check(editor.story["steps"][-1] == {"id": id, "name": "Finds the key"}, "+ New step adds a named step")
	editor.undo()
	check(StoryData.find(editor.story, "steps", id).is_empty(), "adding a step undoes")
	editor.queue_free()
	await _frames(1)
```

- [ ] **Step 2: Run, expect failure.**
- [ ] **Step 3: Implement** the Interfaces above.
- [ ] **Step 4: Run, expect `0 failed`.** Also open the editor (`godot --path godot`), select the Mayor, and check the dropdowns read as plain names.
- [ ] **Step 5: Commit** — "Pick story steps from dropdowns in the dialogue editor".

### Task 3: The Story steps panel

**Files:**
- Modify: `godot/scripts/editor_mode.gd` (`_rebuild_outline`, `_rebuild_inspector`, new `_inspect_steps`, `_delete_step`, `_move_step`)
- Test: `godot/tests/run_tests.gd`

**Interfaces:**
- Consumes: `step_uses`, `step_name` (Task 1); `_new_step` (Task 2).
- Produces:
  - Selection kind `"steps"` with `id` = highlighted step id or `""`. Outline gets a "Story steps" list button under the story title in the STORY section.
  - `_inspect_steps() -> void` — a card per step in order: name `_line_edit` (sets `name` only), "Done when:" / "Unlocks:" / "Hides:" rows from `step_uses`, each a button "<Character name>: “<choice or line text>”" calling `_go_to("character", id)`; warning "Nothing completes this step yet" when `sets` is empty; up / down / delete buttons; "Add step" at the end calls `_new_step("New step")`. The card whose id equals `selected["id"]` gets the `SELECT_COLOR` border/background.
  - `_move_step(index: int, delta: int) -> void` — swap with neighbour, `_changed(false, false, true)`.
  - `_delete_step(id: String) -> void` — if `step_uses` totals 0, remove; else `_ask("%d lines and choices use this step. Remove it from them?" % total, ...)` which clears those fields to `""` and removes the step; both via `_changed(false, true, true)`.

- [ ] **Step 1: Failing tests**

```gdscript
func test_editor_steps_panel() -> void:
	var editor = StoryEditor.new()
	root.add_child(editor)
	editor.load_story(sample(), SAMPLE)
	editor._select("steps", "")
	await _frames(2)
	check(editor.inspector.get_child_count() > 0, "the steps panel builds")
	var first: String = editor.story["steps"][0]["id"]
	editor._move_step(0, 1)
	check(editor.story["steps"][1]["id"] == first, "steps can be reordered")
	editor.queue_free()
	await _frames(1)

func test_editor_rename_step_keeps_links() -> void:
	# rename "learned_cycle" via the data, then check sets/requires still point at it
	var editor = StoryEditor.new()
	root.add_child(editor)
	editor.load_story(sample(), SAMPLE)
	await _frames(1)
	StoryData.find(editor.story, "steps", "learned_cycle")["name"] = "Knows the water cycle"
	var uses := StoryData.step_uses(editor.story, "learned_cycle")
	check(uses["sets"].size() >= 1 and uses["requires"].size() >= 1, "renaming keeps every link")
	editor.queue_free()
	await _frames(1)

func test_editor_delete_step_and_undo() -> void:
	var editor = StoryEditor.new()
	root.add_child(editor)
	editor.load_story(sample(), SAMPLE)
	await _frames(1)
	editor._delete_step("learned_cycle")
	# _ask shows a dialog; confirm it the way existing tests do, or call the confirm callable directly
	check(StoryData.find(editor.story, "steps", "learned_cycle").is_empty(), "deleting removes the step")
	check(StoryData.step_uses(editor.story, "learned_cycle")["requires"].is_empty(), "and clears its links")
	editor.undo()
	check(not StoryData.find(editor.story, "steps", "learned_cycle").is_empty(), "undo brings it back")
	check(StoryData.step_uses(editor.story, "learned_cycle")["requires"].size() >= 1, "with its links")
	editor.queue_free()
	await _frames(1)
```

(If `_ask` can't be confirmed from a test, split `_delete_step` into the prompt and `_remove_step(id)`, and test `_remove_step`.)

- [ ] **Step 2: Run, expect failure.**
- [ ] **Step 3: Implement** the Interfaces above; wire the Task 2 "→" buttons to `_select("steps", id)`.
- [ ] **Step 4: Run, expect `0 failed`.** Open the editor, click "Story steps", check the sample's steps, links and reorder by hand.
- [ ] **Step 5: Commit** — "Add a Story steps panel to the editor".
