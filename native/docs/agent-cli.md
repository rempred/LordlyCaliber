# Using Lordly Caliber from an agent

Lordly Caliber ships a local command-line tool (`LordlyCaliber-cli.exe`) alongside the desktop editor. Both share the same `.lcproject` ZIP bundle format (`project.json` + deduplicated binary `media/`), domain validators, N64 C/MIPS compiler, Expansion Pak extension builder, save/army serializer, and ROM export checks.

Run `LordlyCaliber-cli` with no arguments for a short introduction, `--guide` to read this guide (no ROM required), `--systems` to browse all game mechanics, domain, and workflow guides, `--system TOPIC [--toc | --section HEADING]` to read a chapter or one section without loading the whole file, or `--capabilities` / `--schema-op OP` for JSON contracts.

---

## Quick routing: user goal to exact CLI command

| What the user wants | Read / inspect first | Edit / author / verify with |
| --- | --- | --- |
| **Step-by-step modding recipes & common pitfalls** | `--system workflows` (or `--system workflows --toc`) | Follow the checklist for custom content, cutscenes, events, or C/ASM patches |
| **Game rules & formulas** (damage, accuracy, alignment, status, Chaos Frame, Legions) | `--systems`, then `--system TOPIC` (or `search` with `query`) | `rules` / `rules.set`, `attacks` / `attack.set`, or `patch.put` |
| **Trace a game function, assembly routine, or RAM global** | `search` -> `symbol` (`name`, `address`, or `offset`) -> `xrefs` -> `read` (`symbol` or `path`) / `find` (`scope`) / `assembly` (`symbol`) / `region` (`offset` or `name`) | `patch.check` -> `patch.put` -> `routine.check` (`useProjectBuild: true`) |
| **Complex new C mechanics, lookup tables, or persistent mutable state (`8 MiB` Expansion Pak)** | `extension.options` (`newStorage: true`, `details: true`), `--system extension-selection` | `patch.put` (`allocation: "expansionPak"`, `language: "c"` or `"asm"`) + tiny in-place `jal`/`j` hook -> `routine.check` (`placements: ["expansionPak", ...]`) |
| **Classes, equipment & consumables** (stats, growth, resistances, prices, weapon status-on-hit, raw bytes) | `fields`, `choices`, `records` (`includeHex: true`) | `set` (`values`, `statusOnHit` on `items`, or raw `hex` / `bytePatches`), `create`, `rename`, `delete`, `restore` |
| **Descriptions, names & text banks** (classes, attacks `0..254`, locations, items, consumables, random name pools) | `--system names-and-text`, `text` (omit `bank` to list banks; pass `classId` / `attackId` / `locationNode`), `domain` (`personalNames`, `nameTables`) | `text.set` (`classId`, `attackId` `1..254`, `locationNode`, or `bank` + `id`), `rename`, `domain.set` |
| **Attacks, spells, battle banners & attack audio** | `attacks` (`includeChoices: true`), `--system audio-and-sound` | `attack.set`, `create` (`kind: "attacks"`), `rename`, `effect.check`, `--workspace` `attackAudioEditor` |
| **Promotions, class families & automatic evolution** | `promotions`, `--system class-change`, `--system automatic-classes` | `promotion.set` (`familyId`, `gates`, `createFamily`, `familyLinks`, `automatic`) |
| **Consumable item effects & healing trees** | `consumables.effects` (`includeCatalog: true`), `use.animation` | `consumable.effect.set` (auto-upgrades schema v3 & healing text) |
| **Global rules, bugfixes, hardware target (`4mb`/`8mb`), HUD toggles, BGM & leader affinity** | `rules` | `rules.set` (`hardwareTarget`, `bugfixes`, `fatigueTierHud`, `battleBgm`, `situationBgm`, `experienceScalePercent`, `gameRules`, `leaderAffinity`) |
| **Audio, custom music, MIDI Mix Studio & stage-map tracks** | `rules`, `music.tracks`, `music.instruments`, `music.midi.inspect`, `scenario`, `domain` (`customMusic`), `--system audio-and-sound` | `music.midi.set`, `music.track.remove`, `rules.set` (`battleBgm`, `situationBgm`), `scenario.set` (`bgmTrack`), `domain.set` (`customMusic`) |
| **Shops & town shop assignments** | `shops`, `world.towns` (`unusedOnly: true`), `--system shops` | `shop.set` (`equipment`, `consumables`, `assignTownId`), `create` (`kind: "shops"`) |
| **World strongholds, custom scenario POIs & buried treasures** | `world.towns`, `world.scenario`, `--system world-resources` | `world.town.set`, `world.scenario.set` (`siteAllegiance`, `addSite`/`addSites`, `setSite`, `removeSiteRow`, `addTreasure`, `setTreasure`) |
| **Campaign world map (`1..40` nodes, roads & icons) & New Campaign setup** | `--system campaign-world-map`, `campaign.map`, `campaign.setup`, `artwork.export` (`campaignMapPreview`) | `campaign.map.set` (`node`/`nodes`, `addRoad`/`setRoad` with `waypoints`, `clear`, `startEmpty`), `campaign.setup.set` (`initialize: true` on first use, `location`, `goth`, `chaos`, `armies`) |
| **Scenarios (`mode: "exact" \| "mapOnly" \| "blank"`), squads, Enemy Legions, 3x3 formations, AI routes & Portal Spawners** | `scenarios`, `scenario`, `route.check`, `domain` (`portalSpawner`), `--system scenario-resources` | `create` (`kind: "scenarios"`), `scenario.set` (`addSquad`/`addSquads`, `squad`/`squads` with `legionGroup`/`legionPattern`, `bgmTrack`), `domain.set` (`portalSpawner`), `route.check` |
| **Neutral encounters & training opponents** | `encounters`, `training` | `encounter.set`, `training.set` |
| **Battlefield terrain (`1..14`, city paving `32..35`, erase `255`), boundaries, peaks & city props (`0..359` deg)** | `battlefield` (`includeCityAssets: true`), `artwork.export` (`battlefieldPreview`), `--system battlefield-maps --toc` | `battlefield.set` (`paint`/`paints`, `moveSite`, `boundary`, `addPeak`, `placeCity`/`placeCities`, `moveCity`) |
| **Direct ROM table/container inspection & low-level ROM editing** | `--system rom-and-overlays`, `bytes`, `lzss`, `assets`, `asset` (with `hex` + `stride` + `schema`), `rom.map`, `rom.diff` | `patch.check` -> `patch.put` (`language: "hex"` / `"data"`, `container: "lha" \| "lzss"`, `allocation: "fixed" \| "romTail"` + `repoint`) |
| **Spoken dialogue, cutscenes & story/mission events** | `--system scene-authoring --toc`, `--system scenario-events --toc`, `dialogues`, `scenes`, `events` | `dialogue.set`, `scene.set`, `event.set`, `scene.check`, `--workspace` Cutscenes Stage preview |
| **Combat animations & artwork** | `--system combat-animations-and-art`, `combat.motions`, `combat.assignments`, `artwork.export`, `icon`, `sprites` | `combat.replace`, `combat.weaponLayers`, `combat.copy`, `combat.loop.set`, `artwork.import`, `sprite.import` |
| **Build playtest saves (`.sra`) with custom Characters, Squads, Soldiers & Legions** | `--system saves-and-playtesting`, `missions`, `save.inspect` (`file` or `newArmy: true`) | `save.edit` (`outputFile`) -> `playtest.seed` (`saveFile`, `mission` or `choice`, `outputSave` / `project64Exe`) |
| **Reference checks, export issues & desktop UI automation** | `uses`, `issues`, `changes`, `agent.edits` | `--workspace` (`pages`, `openPage`, `navigate`, `controls`, `select`, `pointer`, `activate`, `image`, `save`, `export`) |

---

## Essential execution rules

1. **Source ROMs are strictly read-only.** Always pass the clean retail US Rev 0 ROM to `--rom` and any existing project (`.lcproject` ZIP, folder, or `.json`) to `--project`. Write saves to `--save-project` and playable builds to a separate `--output` path. Never feed an exported ROM back as the next `--rom` for further editing.
2. **Project mutations require a destination or check flag.** Any batch that modifies project state fails unless you pass `--save-project PATH`, `--output PATH`, `--build-plan`, or `--build-dir FOLDER`. (`save.edit` and `playtest.seed` write standalone `.sra` files directly and do not mutate the project.)
3. **Avoid inline JSON in Windows PowerShell.** PowerShell strips inner double quotes when forwarding arguments to native executables. Always write commands to a file and pass `--commands path/to/commands.json`, pipe to `--commands -`, or use `reference/lordly_client.py`. Wrap even a single operation in a JSON array `[...]`.
4. **Stay context-safe when reading docs and schemas.** Use `--systems` to pick a topic, `--system TOPIC --toc` to preview headings and line counts of large guides, `--system TOPIC --section HEADING` to pull only the section you need, and `--schema-op OP` instead of dumping the full `--schema`.
5. **Validate against the selected operation.** Check nested object keys, list entries, required fields, scalar types, alternatives and bounds. A string such as `"0x1000"` works for `extension.options.requiredBytes` and other `intOrHex` fields. Ordinary integer fields such as `page.limit` require a JSON number. Use JSON booleans for flags.
6. **Prefer structured operations first, then in-place C/ASM, shiftable C or an Expansion Pak module.** Never raw-hex-edit over regions managed by editor descriptors; export updates all descriptors and recalculates the CIC-6102 CRC automatically.

### Requests, results and files

`--schema` lists **106 structured operations** in `operations` and **27 workspace operations** in `workspaceOperations`. For a structured request, start with `--schema-op records` or the operation of interest. Its `example` is one command. Put it in an array for `--commands`. Validate each `results` value against `response`. For operations with `supportsPage: true`, add `"page": {"start": 0, "limit": 20}` to get `start`, `total` and `items`.

The default batch validates every request recursively before executing the first command. A failure identifies the command and field. `--read-batch` accepts independent reads without file output and returns an `ok` flag and either `result` or `error` per row. Use a normal batch for any project mutation, save edit or file destination.

Keep outputs separate from the ROM, command file, project input and referenced input files. The CLI rejects collisions between the report, ROM export and project destination. An explicit `--save-project` may update the open project. Staged outputs such as PNGs and saves reject duplicate destinations. A later command can read a newly staged save before it appears on disk. Command failure discards pending writes. The CLI prepares all staged files before publishing them, then replaces each file atomically. An operating system failure during the final replacements can leave earlier files committed.

### Choosing edit options

- Read `campaign.setup` first. When `initialized` is false, the first write requires `{"op":"campaign.setup.set","initialize":true,"location":1,"goth":5000}`. Initialization replaces active squads, deployments, story handlers and event bindings. Omit `initialize` for subsequent changes.
- For `save.inspect` and `save.edit`, choose at most one source from `file`, `army` and `newArmy: true`. In `save.edit`, `toReserve.member` and `setSquad.leader` take non-leader squad slots `1..4`. Character IDs select a different kind of record. The save file's `slot` is a separate field.
- The CLI rejects conflicting selectors. Choose one of `motion` and `attack` for an animation, one of `id` and `patch` for `patch.check`, and one of `candidateRom` and `useProjectBuild: true` for `routine.check`. Keep `scene.set` restoration separate from edits.
- Inspect `combat.loop` before changing an ending. For class 8 on the player side, retail sequence 22 is editable. `combat.loop.set` makes a private copy when the ending changes. Scripted sequences retain their own controls.

---

## Pre-export and playtest checklist

1. Run `{"op": "issues"}` and resolve warnings before building a playable ROM.
2. Confirm no shop stocks a `0`-price item (other than dated Item `250`, Tempest). `0`-price shop stock divides by zero at `0x80218B7C` in `func_0019B26C`; export blocks `0`-price shop items automatically.
3. Check equipment side effects: changing a shared default item's `equipType` affects every class that wears it, and on multi-weapon classes the first weapon slot (`equipment0`) sets attack element and weapon `statusOnHit`.
4. Confirm custom attack help text (`attackId: 159..254`) uses `text.set` (auto-relocated via `LCACTX01`), and custom class descriptions (`classId >= 165`) use `text.set` with `classId` (never raw `bank: "classes"` indices `165..224`, which hold retail UI strings).
5. Export to a separate test ROM path, confirm reopening succeeds, and stage a targeted `.sra` with `save.edit` + `playtest.seed` for cold-boot emulator verification (savestates restore RAM and can hide ROM patches).

---

## Connecting an agent & reporting CLI issues

1. Open `LordlyCaliber.exe` -> **File -> CLI & agent activity...** to copy the CLI path or starter prompt, or inspect recorded agent edits and **File -> Review project changes...**.
2. Tell the user immediately whenever you encounter a CLI error, schema mismatch, or unexpected behavior, even if you find a workaround. Draft a concise report (CLI version, exact command/steps, expected vs actual results, and verified workaround with private paths redacted) and ask:
   > Would you like to post this report in Discord yourself, or do you approve me filing it as a GitHub issue?
   Only open an issue at `https://github.com/rempred/LordlyCaliber/issues/new` after explicit user approval.

---

## Running commands safely (Python & `--workspace`)

Use the bundled standard-library client (`reference/lordly_client.py` in a release ZIP, or `docs/lordly_client.py` in source):

```python
from lordly_client import Client

client = Client(r"C:\LordlyCaliber\LordlyCaliber-cli.exe", r"C:\ROMs\Ogre Battle 64 [!].v64")

reads = client.read_batch([
    {"op": "read", "symbol": "battle_count_legion_support_soldiers", "startLine": 1, "endLine": 60},
    {"op": "xrefs", "address": "0x801969b8", "size": 110},
])

report = client.request(
    [
        {"op": "set", "table": "classes", "ids": [6], "values": {"strBase": 55}},
        {"op": "attack.set", "id": 5, "powerPercent": 120},
    ],
    save_project="MyMod.lcproject",
    output=r"C:\ROMs\Test\Ogre Battle 64 [!].v64",
)
```

- **Headless verification & `--workspace`:** Run `scene.check` (reports `stopCategory` alongside `status`), `effect.check`, `route.check`, and `routine.check` directly in `--commands`. For visual UI or cutscene Stage capture, run `LordlyCaliber-cli --rom <rom> [--project <project>] --workspace -`: Stage preview supports `cutsceneScenes` selection by text or row, synchronous `set` on `scenePosition`, batched `activate` on `sceneStep` with `"count"`, and `pointer` `"action": "click"` to advance `@p` dialogue prompts.

`Client(..., timeout=seconds)` limits workspace startup and each request. A timeout raises `CliError` and closes the session so a late reply cannot be mistaken for another command. Recent stderr diagnostics are retained even while the client waits for JSON.

## Tracing game code & low-level ROM work

- **Code discovery:** `search` -> `symbol` -> `xrefs` -> `read` / `find` / `assembly` / `region`. See `--system research-workbook` and `--system game-code`.
- **In-place vs Expansion Pak (`0x80500000..0x807DFFFF`):** Single-part and multi-part `.rodata` C functions compile in place (`4 MiB` compatible); larger modules or mutable state use `patch.put` (`allocation: "expansionPak"`) loaded at cold boot via `LC06UEXT` (`z64 0x27C5B00`) with automatic symbol binding for in-place `jal`/`j` hooks. See `--system extension-selection` and `--system routine-check`.
- **Direct ROM toolbox:** Inspect raw tables and compressed containers with `bytes`, `lzss`, `assets`, `asset` (`stride` + `schema`), `rom.map`, and `rom.diff`; write byte-aligned or container-repacked patches with `patch.put` (`language: "hex" | "data"`, `container: "lha" | "lzss"`, `allocation: "fixed" | "romTail"` + `repoint`). See `--system rom-and-overlays`.

## Shiftable C on 4 MiB RAM

Use `[{"op":"scopes","overlayId":0,"includeProducers":true}]` to list the KMC producers, accepted body names and retail source hashes for an overlay. You can also filter by `scope`, exact `producer` path or `shiftableOnly`. Check the separate ROM, successor, slab and heap limits and the project's `activeFeatureConflicts` before choosing a target.

Both forms take `id`, `language: "c"`, the producer's `sourceSha256` as `expectedSourceSha256`, and either `source` or a UTF-8 `sourceFile`. Set `enabled: false` to store a disabled patch.

* Use `unit: "src/engine/class_table_queries.c"` for a complete translation unit.
* Use `owner: "class_get_movement_type"` with `shiftable: true` for a single body including its braces. `target` is an alias for `owner`.

The `stock4mbBudget` estimate in the rules report is advisory. `exceedsHardFloor` and `tightWarning` compare projected heap space with 1,424 KiB and 1,488 KiB. Export checks the actual linked layout, including permanent data and overflow rounded to 4 KiB pages. Use `buildTelemetry.free4mbHeapKiB` for the measured whole KiB available to Arena 0.

Use `patch.check` to link in the current project, `patch.put` to install and `patches` to inspect. The `patch.check`, `--build-plan` and `--output` reports include `shiftedScopes` and `buildTelemetry` (`overflowRamBase`, `overflowBytes`, `overflowBssBytes`, `permanentRamBase`, `permanentRamBytes`, `free4mbHeapKiB`, `shiftedScopeCount`, `skippedSymbols`). A shifted `--output` export writes `<output>.layout.json` and reports its path in `layoutFile`. Keep that file with the ROM for `routine.check`. See `--system workflows` for a complete request.

## Named patches and workspace readback

For an in-place or Expansion Pak patch on a KMC producer with several functions, pass the member name or its legacy alias in `patch.owner` or `patch.target`. Supply just the replacement C function and its declarations. The entry defaults to the canonical name. In-place patches use the verified member extent. With `allocation: "expansionPak"`, a named replacement installs an entry jump automatically. Unnamed modules still need an explicit hook. IDO imports are available for inspection.

Look up a workspace request with `--schema-op workspace.set`. Send `{"op":"set","name":"scenePosition","value":120,"autoAdvance":false,"readBack":true}` to seek to update 120 and return the control state. For editable fields, `commit` defaults to true. Set it to false to leave a draft. The workspace operation `set` addresses a control by name or ID. The structured operation `set` edits table records.

A vetoed tab change, selection or Stage seek returns `ok: false`. Resolve the draft and inspect the actual selection before continuing. After `navigate`, send `{"op":"inspect"}` and read `result.selection`. Workspace `export` applies valid pending edits before taking its build snapshot. An unresolved edit blocks the export. Close modal dialogs before `save` or `export`.

## Wave 6.5 verification recipe

Use a clean US Rev 0 copy and the N64 tools. Run the Release `native_agent_cli` test, `agent_cli.py`, `agent_activity.py` and `agent-patch-example.py` in fresh output directories. For an unpackaged Release build, pass the Qt prefix to `agent_activity.py --qt`. This enables the offscreen platform and stages the guide temporarily if the build lacks a reference directory.

The suite supplies `portrait.png` (40 by 48), `hero.png`, `hit_0.png`, `hit_1.png` and `partisan.png` (16 by 16) and a temporary destination for `playtest.sra`. Run `create` before `delete`, `sprite.import` before `sprite.export` and `patch.put` before checking, disabling or removing `my_patch`. The save examples use `newArmy: true`.

| Input | Expected behavior | Observed |
| --- | --- | --- |
| Published requests and the fixtures listed here | All 106 results and every supported page match the advertised schemas. Malformed nested requests fail before execution. | 106 examples and 37 paged requests passed recursive native response validation. No skips. |
| Class 8 player sequence 22, a scripted track and a saved project | Inspection leaves the retail project unchanged. A loop edit persists after reopening. Scripted tracks reject the edit. | Sequence 22 changed from play once to loop. The reopened project retained it, Heal Leaf at 150, the XP scale, map name and terrain edit. Sequence 5 rejected the edit. |
| Custom library, noisy workspace and a stalled reply | Extraction uses the selected library. Diagnostics drain while replies arrive. A stalled call times out. | The client rejected an empty library and extracted 1,241 files from the selected library. It drained over 1 MiB per reply and enforced both startup and request timeouts. |
| Actor identity and roster scan members in shared C files | Both patches fit, the exported instructions match and the five predicate cases pass. | The disabled baseline matched byte for byte. Five predicate cases passed. The no-match scan visited 100 retail rows and 50 patched rows. Gameplay was outside this check. |

## Wave 6.3 verification recipe

Run the Release `native_agent_cli` test with a clean US Rev 0 ROM and the N64 toolchain.

| Input | Expected behavior | Observed |
| --- | --- | --- |
| Extract sources and look up calendar siblings, a legacy name and IDO code | 868 units and 1,241 authenticated files, member-specific rows and matching owner searches | 5,626 parts matched. Editing the copied IDO source blocked extraction. |
| Disassemble func_0021EBBC and ambiguous overlays, filter xrefs and decode conditional stores | Both ranges, explicit overlay choice, bounded references and no stale register values | 2,568 instructions. Both overlay choices, reference filters and conditional stores passed. |
| Check and export a calendar member and an Expansion Pak module | Reopened bytes match preflight, adjacent members retain their original bytes | All 4,319 shared members matched retail. Both placements passed. A conflicting patch failed preflight. |
| Inspect workspace schemas and navigate effects, events and scenes | 27 operations, selected IDs and controller state, rejected changes report errors | All 27 schemas passed. Both effects editors, Trigger Board and Stage reported the selection. Vetoes preserved it. |
| Export with a pending draft and query project uses | Valid changes reach the ROM, invalid edits block export, each reference kind resolves | Heal Seed reopened at 142. An invalid Stage field blocked export. All eight added kinds matched the engine. |
