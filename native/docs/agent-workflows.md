[Game systems index](game-systems.md)

# Agent Modding Workflows & Pitfalls

Concise end-to-end recipes and real-world operational traps for `LordlyCaliber-cli`. Use `--schema-op OP` to inspect exact JSON parameters for any operation mentioned below.

## Recipe 1: Custom Class, Item, and Attack Pipeline

Build and verify custom gameplay content in one clean sequence:

1. **Create records from working templates:**
   - `{"op": "create", "table": "items", "name": "Solar Lance", "template": 1}` (new items default to `price: 100`; always keep a positive `price > 0` if sold in a shop).
   - `{"op": "create", "kind": "attacks", "name": "Solar Pierce", "template": 5}` (allocates attack ID `159..254`).
   - `{"op": "create", "table": "classes", "name": "Sun Lancer", "template": 6}` (defaults `"promotable": false`).
2. **Author stats, attacks, and help text:**
   - Configure attack math/visuals with `attack.set` (`id`, `element`, `powerPercent`, `targetPattern`, `strikeCount`, `status`).
   - Set custom attack help text with `{"op": "text.set", "attackId": 159, "text": "Radiant thrust against one foe."}` (export relocates the `actions` bank automatically via `LCACTX01`).
   - Set custom class descriptions with `{"op": "text.set", "classId": 165, "text": "..."}` (never write raw `bank: "classes"` indices `165..224`).
   - Assign default gear (`equipment0`..`equipment3`) and row attacks (`attack0`..`attack2`, `attackCount0`..`attackCount2`) with `set` on `classes`.
   - If the class should be manually promotable, set its family/gates via `promotion.set`.
3. **Wire into the world, validate, export, and seed a playtest save:**
   - Stock new items in a shop via `shop.set` (`equipment`, `consumables`) or give them to an enemy squad via `scenario.set`.
   - Run `{"op": "issues"}` and fix any warnings, then export with `--save-project MyMod.lcproject --output TestROM\OgreBattle64.v64`.
   - Stage a ready-to-play `.sra` battery save using `save.edit` (`newArmy: true`, `createSquad`, `setTableValue` on `equipment`) + `playtest.seed` (`mission` or `choice`, `outputSave`), then cold-boot the exported ROM.

### Consumable models and campaign setup

Read `{"op":"consumables.effects","ids":[1,11,16]}` before changing the effect. Check `modelKey` and `sharedItemIds` to see which items share a model. A fixed amount takes `magnitude`. A range takes both `minimum` and `maximum`. Use integer values and choose one shape.

```json
[
  {"op":"consumable.effect.set","id":1,"model":{"magnitude":150}},
  {"op":"consumable.effect.set","id":16,"model":{"minimum":3,"maximum":7}},
  {"op":"consumables.effects","ids":[1,11,16]}
]
```

Heal Leaf should now report 150. Items 11 and 16 should both report the range 3 through 7. Save to a project and repeat the read after reopening.

Read `{"op":"campaign.setup"}`. On an uninitialized project, use `{"op":"campaign.setup.set","initialize":true,"location":1,"goth":5000}` only when you intend to replace active squads, deployments, story handlers and bindings. Read the setup again and check `initialized` and `goth`. Later updates such as `{"op":"campaign.setup.set","goth":6000}` preserve the existing setup.

## Recipe 2: Cutscene Authoring and Visual Verification

1. **Clone or create a cutscene:** `create` (`kind: "scenes"`, cloning a retail scene or starting blank) and inspect with `{"op": "scene", "selector": ..., "includeActions": true}`.
2. **Respect cloned retail `Wait` barriers:** Retail scenes often contain control windows or branch-local `Wait` barriers that block high-level `removeAction` or `insertAction` before the barrier. Clear unwanted retail steps bottom-up with `scene.set` `removeCommand` while preserving the `Wait` barrier, then `insertAction` after it. See `--system scene-authoring --toc`.
3. **Author dialogue text cleanly:** Use `dialogues` -> `dialogue` -> `dialogue.set`. Keep speaker names, portraits, and `@p` (press-A page prompt) markers intact. See `--system dialogue-runtime --toc`.
4. **Verify headlessly with `scene.check`:**
   - Run `{"op": "scene.check", "selector": ..., "autoConfirmDialogue": true, "useLaunchPlan": true}`.
   - Inspect both `status` and `stopCategory`: `scene.check` distinguishes script bugs from unsupported renderer/battle opcodes or fade queries (`0x7f`) cleanly. Use explicit Create Actor (`kind: 20`) when you want headless actor verification without battle-roster materialization (`0xAB`).
5. **Visually capture in `--workspace` Stage preview:**
   - Open `["Story and Cutscenes", "Cutscenes", "Stage"]` (check `cutsceneModifiedOnly` if needed) and select the scene in `cutsceneScenes` by text or row index.
   - Seek directly with `{"op": "set", "name": "scenePosition", "value": 120}` (synchronous), batch-step with `{"op": "activate", "name": "sceneStep", "count": 30}`, advance `@p` dialogue prompts with `{"op": "pointer", "name": "sceneCanvas", "action": "click", "x": 160, "y": 120}`, and grab screenshots with `{"op": "image", "name": "sceneCanvas", "file": "shot.png"}`.

## Recipe 3: Scenario Events and Squad Wiring

1. **Choose one `event.set` form.** Read `{"op":"events","row":4}` and keep the trees you want to preserve. With a list called `trees`, these Python requests are equivalent.
   ```python
   nested = {"op": "event.set", "trees": {"row": 4, "trees": trees}}
   top_level = {"op": "event.set", "row": 4, "trees": trees}
   ```
   Supply `id` and `name` for each tree. An `if` node may omit `else` when the false branch is empty. Use `{"op":"event.check","row":4,"group":2,"state":{"targetTown":1,"chaos":60}}` to inspect the resulting trace and diagnostics.
2. **Adding custom enemy squads and recruit templates:**
   - Add new `enemydat` template rows (`556+`) with `scenario.set` `addSquadTemplateRow`; `event.set` `recruit` accepts both retail and newly added custom template IDs.
   - In `scenario.set` `squad` / `addSquad`, use `"allied": true` for allied squads (omitting it defaults to enemy).
3. **Validate squad pathing before export:** Run `{"op": "route.check", "scenario": <key>, "squad": <row>}` or `{"op": "route.check", "classes": [34, 1, 1, 1, 1]}`.

## Recipe 4: C/ASM Code Patch and Verification

1. **Research before writing code:** Run `search` -> `symbol` -> `xrefs` -> `read` (`symbol`) -> `extension.options` (`newStorage: true`, `details: true`) and `scopes` to choose an in-place owner, shiftable C on 4 MiB RAM or an `allocation: "expansionPak"` module (`0x80500000..0x807DFFFF`). See `--system extension-selection`.
2. **Preflight and install:**
   - Check fit and emitted disassembly with `patch.check`, then persist with `patch.put`.
   - If a patch uses `"after": "<builtin-module>"` (such as `"class-runtime"`), verify that its target byte span does not collide with the builtin module's relocation span, or narrow the hook window outside the conflict.
3. **Unit-test with `routine.check`:**
   - Pass `"useProjectBuild": true`, `"entry": {"symbol": "..."}`, and `"placements": [...]` (include `"expansionPak"` if calling into `0x80500000+`).
   - **`v0` is a built-in observation:** Do NOT declare `{"name": "v0", "register": "v0"}` inside `observe`. When your candidate intentionally returns a different `v0`, list `"v0"` directly in `allowDifferences`, `expectOriginal`, and `expectCandidate`. See `--system routine-check`.
4. **Cold-boot verification:** Export to a separate ROM path and confirm behavior through a natural boot or seeded `.sra` save (never rely on a savestate that restores old RAM over your code patch).

## Recipe 5. Change a C body on 4 MiB RAM

Start from a clean US Rev 0 ROM. This test mod gives every class movement code 1. Inspect the producer first with `[{"op":"scopes","producer":"src/engine/class_table_queries.c"}]`. Check that `class_get_movement_type` appears in `functionBodies` and that the source hash matches the example.

Save the following array as `movement.json` and run it with `--commands movement.json --build-plan`. The project stays in memory for this check.

```json
[
  {"op":"patch.put","patch":{
    "id":"movement_test","language":"c","owner":"class_get_movement_type",
    "shiftable":true,"source":"{ return 1; }",
    "expectedSourceSha256":"AB5B7BE7240CB7EB05FA67BFA05751C5D842E8C8B7B7C560A2CD8E07411532C4"
  }},
  {"op":"patch.check","id":"movement_test"},
  {"op":"routine.check","useProjectBuild":true,
   "entry":{"symbol":"class_get_movement_type"},
   "placements":["cold-boot-loader-00040e80"],
   "cases":[{"name":"Knight","registers":{"a0":5,"a1":5},
             "expectOriginal":{"v0":2},"expectCandidate":{"v0":1},"allowDifferences":["v0"]}]}
]
```

Check `preflightPassed`, the linked scopes and the routine result. Repeat with `--save-project movement.lcproject --output movement.v64` to keep the edit and export. Keep `movement.v64.layout.json` beside the ROM. Run the last operation again with `"candidateRom":"movement.v64"` in place of `"useProjectBuild":true`. For a complete file edit, replace `owner`, `shiftable` and `source` with `unit` and `sourceFile`, retaining the same retail digest.

## Common Pitfalls Quick Reference

- **PowerShell quote stripping:** Never pass inline JSON like `--commands "[{...}]"` in Windows PowerShell; write a `.json` file and pass `--commands path\to\commands.json` or use `reference/lordly_client.py`.
- **Zero-price shop crash (`0x80218B7C`):** Stocking any `price == 0` item in a shop (other than dated Item `250`, Tempest) triggers a divide-by-zero crash in `func_0019B26C`. Export blocks this automatically.
- **Shared default-item `equipType` edits:** Changing `equipType` on a retail item changes it for every class using that item as a default (`equipment0`..`equipment3`). Create a new item instead if only one class needs a different weapon/armor type.
- **Multi-weapon first-slot precedence:** On classes that equip weapons in two slots, slot 0 (`equipment0`) determines the attack's element and `statusOnHit`; the second weapon still adds stats and resistances.
- **Never edit an exported ROM:** Always reopen the clean retail US Rev 0 ROM plus your `.lcproject` bundle for further changes.

## Modder reference

- **Related guides:** `--guide` (`agent-cli.md`), `--system game-code`, `--system extension-selection`, `--system routine-check`, `--system scene-authoring`, `--system scenario-events`, `--system saves-and-playtesting`.
- **Client helper:** `reference/lordly_client.py` (in release ZIP) or `docs/lordly_client.py` (in source).
