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
| **Global rules, XP scale, clock, status strength & leader affinity** | `rules` | `rules.set` (`experienceScalePercent`, `gameRules`, `leaderAffinity`) |
| **Shops & town shop assignments** | `shops`, `world.towns` (`unusedOnly: true`), `--system shops` | `shop.set` (`equipment`, `consumables`, `assignTownId`), `create` (`kind: "shops"`) |
| **World strongholds, custom scenario POIs & buried treasures** | `world.towns`, `world.scenario`, `--system world-resources` | `world.town.set`, `world.scenario.set` (`siteAllegiance`, `addSite`/`addSites`, `setSite`, `removeSiteRow`, `addTreasure`, `setTreasure`) |
| **Campaign world map (`1..40` nodes, roads & icons) & New Campaign setup** | `--system campaign-world-map`, `campaign.map`, `campaign.setup`, `artwork.export` (`campaignMapPreview`) | `campaign.map.set` (`node`/`nodes`, `addRoad`/`setRoad` with `waypoints`, `clear`, `startEmpty`), `campaign.setup.set` (`location`, `goth`, `chaos`, `armies`) |
| **Scenarios (`mode: "exact" \| "mapOnly" \| "blank"`), squads, 3x3 formations & AI routes** | `scenarios`, `scenario`, `route.check`, `--system scenario-resources` | `create` (`kind: "scenarios"`), `scenario.set` (`addSquad`/`addSquads`, `squad`/`squads`, `addSquadTemplateRow`), `route.check` |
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
5. **Unknown parameters are rejected immediately.** Every operation enforces `additionalProperties: false` against `--schema-op OP`. Hexadecimal strings (`"0x80193bc0"`) and integers are accepted interchangeably.
6. **Prefer structured operations first, then in-place or Expansion Pak C/ASM.** Never raw-hex-edit over regions managed by editor descriptors; export updates all descriptors and recalculates the CIC-6102 CRC automatically.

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

---

## Tracing game code & low-level ROM work

- **Code discovery:** `search` -> `symbol` -> `xrefs` -> `read` / `find` / `assembly` / `region`. See `--system research-workbook` and `--system game-code`.
- **In-place vs Expansion Pak (`0x80500000..0x807DFFFF`):** Single-part and multi-part `.rodata` C functions compile in place (`4 MiB` compatible); larger modules or mutable state use `patch.put` (`allocation: "expansionPak"`) loaded at cold boot via `LC06UEXT` (`z64 0x27C5B00`) with automatic symbol binding for in-place `jal`/`j` hooks. See `--system extension-selection` and `--system routine-check`.
- **Direct ROM toolbox:** Inspect raw tables and compressed containers with `bytes`, `lzss`, `assets`, `asset` (`stride` + `schema`), `rom.map`, and `rom.diff`; write byte-aligned or container-repacked patches with `patch.put` (`language: "hex" | "data"`, `container: "lha" | "lzss"`, `allocation: "fixed" | "romTail"` + `repoint`). See `--system rom-and-overlays`.
