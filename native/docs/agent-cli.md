# Using Lordly Caliber from an agent

Lordly Caliber ships a local command-line tool (`LordlyCaliber-cli.exe`) alongside the desktop editor. Both share the same project format, domain validators, N64 C/MIPS compiler, Expansion Pak extension builder, save/army serializer, and ROM export checks.

Run `LordlyCaliber-cli` with no arguments for a short introduction, `--guide` to read this guide (no ROM required), `--systems` / `--system TOPIC` for game mechanics chapters, or `--capabilities` / `--schema` / `--schema-op OP` for JSON contracts.

---

## Quick routing: user goal to exact CLI command

| What the user wants | Read / inspect first | Edit / author / verify with |
| --- | --- | --- |
| **Game rules & formulas** (damage, accuracy, alignment, status, Chaos Frame, Legions) | `--systems`, then `--system TOPIC` (or `search` with `query`) | `rules` / `rules.set`, `attacks` / `attack.set`, or `patch.put` |
| **Trace a game function, assembly routine, or RAM global** | `search` → `symbol` (`name`, `address`, or `offset`) → `xrefs` → `read` (`symbol` or `path`) / `find` (`scope`) / `assembly` (`symbol`) / `region` (`offset` or `name`) | `patch.check` → `patch.put` → `routine.check` (`useProjectBuild: true`) |
| **Complex new C mechanics, lookup tables, or persistent mutable state (`8 MiB` Expansion Pak)** | `extension.options` (`newStorage: true`, `details: true`), [agent-extension-selection.md](agent-extension-selection.md) | `patch.put` (`allocation: "expansionPak"`, `language: "c"` or `"asm"`) + tiny in-place `jal`/`j` hook → `routine.check` (`placements: ["expansionPak", ...]`) |
| **Classes, equipment & consumables** (stats, growth, resistances, prices, weapon status-on-hit, raw bytes) | `fields`, `choices`, `records` (`includeHex: true`) | `set` (`values`, `statusOnHit` on `items`, or raw `hex` / `bytePatches`), `create`, `rename`, `delete`, `restore` |
| **Descriptions & text banks** (classes, attacks, locations, items, consumables) | `text` (omit `bank` to list banks; pass `bank` alone to list entries, or `classId` / `attackId` / `locationNode`) | `text.set` (`classId`, `attackId`, `locationNode`, or `bank` + `id`) |
| **Attacks, spells & battle banners** | `attacks` (`includeChoices: true`) | `attack.set`, `create` (`kind: "attacks"`), `rename`, `effect.check` |
| **Promotions, class families & automatic evolution** | `promotions` | `promotion.set` (`familyId`, `gates`, `createFamily`, `familyLinks`, `automatic`) |
| **Consumable item effects & healing trees** | `consumables.effects` (`includeCatalog: true`), `use.animation` | `consumable.effect.set` (auto-upgrades schema v3 & healing text) |
| **Global rules, XP scale, clock, status strength & leader affinity** | `rules` | `rules.set` (`experienceScalePercent`, `gameRules`, `leaderAffinity`) |
| **Shops & town shop assignments** | `shops`, `world.towns` (`unusedOnly: true`) | `shop.set` (`equipment`, `consumables`, `assignTownId`), `create` (`kind: "shops"`) |
| **World strongholds, custom scenario POIs & buried treasures** | `world.towns`, `world.scenario` | `world.town.set`, `world.scenario.set` (`siteAllegiance`, `addSite`/`addSites`, `setSite`, `removeSiteRow`, `addTreasure`, `setTreasure`) |
| **Campaign world map (`1..40` nodes, roads & icons) & New Campaign setup** | `campaign.map`, `campaign.setup`, `artwork.export` (`campaignMapPreview`) | `campaign.map.set` (`node`/`nodes`, `addRoad`/`setRoad` with `waypoints`, `clear`, `startEmpty`), `campaign.setup.set` (`startingLocation`, `firstMissionRow`, `startingGoth`, `saveFile`) |
| **Scenarios (`mode: "exact" | "mapOnly" | "blank"`), squads, 3×3 formations & AI routes** | `scenarios`, `scenario`, `route.check` | `create` (`kind: "scenarios"`), `scenario.set` (`addSquad`/`addSquads`, `squad`/`squads`), `route.check` |
| **Neutral encounters & training opponents** | `encounters`, `training` | `encounter.set`, `training.set` |
| **Battlefield terrain (`1..14`, city paving `32..35`, erase `255`), boundaries, peaks & city props (`0..359°`)** | `battlefield` (`includeCityAssets: true`), `artwork.export` (`battlefieldPreview`) | `battlefield.set` (`paint`/`paints`, `moveSite`, `boundary`, `addPeak`, `placeCity`/`placeCities`, `moveCity`) |
| **Direct ROM table/container inspection & low-level ROM editing** | `bytes`, `lzss`, `assets`, `asset` (all with `hex` + `stride` + `schema`), `rom.map`, `rom.diff` | `patch.check` → `patch.put` (`language: "hex"` / `"data"`, `container: "lha" | "lzss"`, `allocation: "fixed" | "romTail"` + `repoint`) |
| **Spoken dialogue, cutscenes & story/mission events** | `dialogues` → `dialogue`, `scenes` → `scene` (`includeActions: true`), `events` | `dialogue.set`, `scene.set`, `event.set`, `scene.check` |
| **Combat animations & artwork** | `combat.motions`, `combat.assignments`, `artwork.export`, `icon`, `sprites` | `combat.replace`, `combat.weaponLayers`, `combat.copy`, `artwork.import`, `sprite.import` |
| **Build playtest saves (`.sra`) with custom Characters, Squads, Soldiers & Legions** | `missions`, `save.inspect` (`file` or `newArmy: true`) | `save.edit` (`outputFile`) → `playtest.seed` (`saveFile`, `mission` or `choice`, `outputSave` / `project64Exe`) |
| **Reference checks, export issues & desktop UI automation** | `uses`, `issues`, `changes`, `agent.edits` | `--workspace` (`pages`, `openPage`, `navigate`, `controls`, `save`, `export`) |

---

## Essential execution rules

1. **Source ROMs are strictly read-only.** Always pass the clean retail US Rev 0 ROM to `--rom` and any existing project to `--project`. Write saves to `--save-project` and playable builds to a separate `--output` path. Never feed an exported ROM back as the next `--rom` for further editing.
2. **Project mutations require a destination or check flag.** Any batch that modifies project state fails unless you pass `--save-project PATH`, `--output PATH`, `--build-plan`, or `--build-dir FOLDER`. (`save.edit` and `playtest.seed` write standalone `.sra` files directly and do not mutate `project.json`.)
3. **`--commands` takes a JSON array `[...]`.** Wrap even a single operation in `[ ]`. (`--read-batch` accepts `--commands FILE`, `--commands -`, or a single positional `FILE`.)
4. **Unknown parameters are rejected immediately.** Every operation enforces `additionalProperties: false` against `--schema-op OP`. Hexadecimal strings (`"0x80193bc0"`) and integers are accepted interchangeably.
5. **Prefer structured operations first, then in-place / Expansion Pak C or ASM.** Never raw-hex-edit over regions managed by editor descriptors; export updates all descriptors and recalculates the CIC-6102 CRC automatically.

---

## Connecting an agent & reporting CLI issues

1. Open `LordlyCaliber.exe` → **File → CLI & agent activity…** to copy the CLI path or starter prompt, or inspect recorded agent edits and **File → Review project changes…**.
2. Tell the user immediately whenever you encounter a CLI error, schema mismatch, or unexpected behavior—even if you find a workaround. Draft a concise report (CLI version, exact command/steps, expected vs actual results, and verified workaround with private paths redacted) and ask:
   > Would you like to post this report in Discord yourself, or do you approve me filing it as a GitHub issue?
   Only open an issue at `https://github.com/rempred/LordlyCaliber/issues/new` after explicit user approval.

---

## Running commands safely (Python & PowerShell)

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

---

## Tracing game code, C/ASM patches & Expansion Pak (`0x80500000+`)

1. **Symbol-first discovery:**
   - `{"op": "search", "query": "legion", "limit": 10}` ranks `reference/mechanics-*.md` guides, accepted C functions, and aliases first.
   - `{"op": "symbol", "name": "battle_count_legion_support_soldiers"}` (or `"address": "0x801efaa0"`, or `"offset": "0x002152FC"`) resolves C owners, unmatched US Rev 0 assembly/data regions, callers, and callees.
   - `{"op": "read", "symbol": "battle_set_result_phase"}` reads the accepted `.c` file if matched, or disassembles the `asm/original/rev0/*.s` region automatically.
   - `{"op": "find", "query": "0x82e", "scope": "c"}` performs literal substring search across C headers/sources, docs, and/or assembly without tokenization loss.
   - `{"op": "assembly", "symbol": "battle_set_result_phase", "count": 16}` and `{"op": "xrefs", "address": "0x801969b8"}` infer US Rev 0 overlay placements and `"space": "ram"` automatically.
2. **In-place C/ASM owners & multi-part `.rodata` C functions (`4 MiB` compatible):**
   - `{"op": "patch.put", "patch": {"id": "my_c", "owner": "func_0022F580", "language": "c", "source": "..."}}` compiles single-part **and** multi-part `(code + switch .rodata)` C owners in place.
   - Explicit ASM slices support `"autoExpectedSha256": true`, `"padWithNop": true`, direct `j 0x80......` / `jal 0x80......` RAM jumps, and out-of-slice PC-relative branches (`bne $v0, $zero, 0x801ec514`).
3. **General-purpose Expansion Pak modules (`0x80500000..0x807DFFFF`, `8 MiB` RAM):**
   - Pass `"allocation": "expansionPak"` on `patch.put` / `patch.check` (`language: "c"` or `"asm"`). Supports multi-function C files, `.rodata` tables, `.data` globals, and `.bss` arrays (`2.81 MiB` capacity), loaded once at cold boot via `LC06UEXT` (`z64 0x27C5B00`).
   - All public functions and globals in enabled `expansionPak` modules are **automatically bound** for in-place `jal` / `j` hooks! See [agent-extension-selection.md](agent-extension-selection.md) and [agent-game-code.md](agent-game-code.md).
4. **FPU-enabled `routine.check`:**
   - Pass `"useProjectBuild": true`, `"entry": {"symbol": "..."}`, and `"placements": ["resource-loader-00213b10", "expansionPak"]` to verify integer + COP1 FPU routines, `stopAddress` prefixes, `watchpoints`, and `stubs` over mounted callees. See [agent-routine-check.md](agent-routine-check.md).
5. **Direct ROM data, struct, LHA/LZSS container, & cart-tail (`0x2800000+`) toolbox:**
   - **Inspect any ROM table or compressed container:** `bytes`, `asset` (`offset` or `name`), and `lzss` (`offset`) return `"hex"`, `"base64"`, `"source": "rom" | "staged"`, and decoded big-endian `"rows"` when given `"stride"` + `"schema"` (`u8`, `s8`, `u16`, `s16`, `u32`, `s32`, `f32`, `ptr`, `hex`, `ascii`, `shiftjis`). Use `rom.map` (`filter: "free" | "lha" | "owned"`) to inspect active ownership spans and free space, and `rom.diff` to compare against `candidateRom` or the staged build.
   - **Edit any ROM data cleanly inside the CLI:** Use `patch.put` with `"language": "hex"` or `"data"` (`"autoExpectedSha256": true`) for byte-aligned hex/struct writes (`source`, `stride`+`rows`, or `bytePatches`), `"container": "lha" | "lzss"` for automatic container repacking, or `"allocation": "romTail"` (`0x2800000..0x4000000`) with `"repoint"` (`"rom32"`, `"resourceKey"`, `"luiAddiu"`, `"luiOri"`). Every export enforces `ExportPlan` single-owner safety, `.v64`/`.z64` byte order, and CIC-6102 N64 checksum updates automatically.

---

## Save / test-army builder & headless simulators

Stage complete playtest `.sra` battery saves and run headless engine checks directly from `--commands`:

- **`save.inspect` / `save.edit`:** Inspect or author `.sra` / `.SaveRAM` / `.ram` saves (`"newArmy": true` starts from a clean project army). `save.edit` supports `createCharacter`, `removeCharacter`, `setCharacter`, `createSquad` (including `recruitClassId`), `disbandSquad`, `setReserveSoldiers`, `addSoldierGroup`, `fromReserve`, `toReserve`, `setSquad` (`cells`, `unity`, `tactic`, `leader`), `setSquadSupplies`, `createLegion`, `joinLegion`, `detachLegionSquad`, `disbandLegion`, and `setTableValue` (`characters`, `equipment`, `consumables`, `game`).
- **`playtest.seed`:** Combine any `saveFile` (from `save.edit`) with a target `"mission"` name or `"choice"` index from `missions`, and write `"outputSave": "test.sra"` (or pass `"project64Exe"` when Project64 is closed to install into its Save folder with automatic backup).
- **`scene.check` / `effect.check` / `route.check`:** Step cutscenes (`ScenePlayback`), battle attack visuals (`EffectPlayer`), and squad movement-type / scenario routes (`RoutePreview`) headlessly without opening `--workspace`.

---

## Combat animations & universal motion IDs (`0–39`)

Query `{"op": "combat.motions"}` for all 40 universal motion selectors and `{"op": "combat.assignments", "classId": 8, "side": "player"}` for assigned sequences:
- `0` Idle (`1–4` variations), `5` Advance, `8`/`36` Battle-end, `11`/`12` Return, `17`/`18` Hit/recoil & recover, `21`/`22` Guard & recover, `23`/`24` Dodge & recover, `25`/`26` Special hit & recover, `29` Death, `32`/`33` Paralysis, `34`/`35` Sleep, `38`/`39` Petrification.
- Edit with `combat.replace`, `combat.copy`, `combat.weaponLayers`, and `combat.loop.set`.

---

## Custom content & headless `--workspace`

- **Custom class safeguards:** `create` (`table: "classes"`) defaults `"promotable": false`; custom class descriptions (`classId >= 165`) must use `{"op": "text.set", "classId": 165, "text": "..."}` (never raw `bank: "classes"` indices `165..224`, which hold retail UI strings).
- **Headless `--workspace`:** Run `LordlyCaliber-cli --rom <rom> [--project <project>] --workspace -` to inspect and drive the 10 desktop tabs (`Classes`, `Attacks and Effects`, `Items and Shops`, `Combat Animations`, `Sprites and Portraits`, `World and Scenarios`, `Story and Cutscenes`, `Names and Descriptions`, `Rules and Balance`, `Playtest and Saves`) via JSON Lines or a JSON array (`pages`, `openPage`, `navigate`, `controls`, `inspect`, `select`, `edit`, `activate`, `image`, `save`, `export`).
