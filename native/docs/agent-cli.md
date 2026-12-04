# Using Lordly Caliber from an agent

Lordly Caliber ships a local command-line tool (`LordlyCaliber-cli.exe`) alongside the desktop editor. Both share the same project format, domain validators, N64 C/MIPS compiler, and ROM export checks.

Run `LordlyCaliber-cli` with no arguments for a short introduction, `--guide` to read this guide (no ROM required), `--systems` / `--system TOPIC` for game mechanics chapters, or `--capabilities` / `--schema` / `--schema-op OP` for JSON contracts.

---

## Quick routing: user goal to exact CLI command

| What the user wants | Read / inspect first | Edit / author with |
| --- | --- | --- |
| **Game rules & formulas** (damage, accuracy, alignment, status, Chaos Frame) | `--systems`, then `--system damage` (or `search` with `query`) | `rules` / `rules.set`, `attacks` / `attack.set`, or `patch.put` |
| **Trace a game function, assembly routine, or RAM global** | `search` → `symbol` → `xrefs` (`calls`, `data`, `pointers`) → `read` / `region` / `assembly` (or `--extract-sources DIR`) | `patch.check` → `patch.put` → `routine.check` |
| **Classes, equipment & consumables** (stats, growth, resistances, prices, weapon status-on-hit) | `fields`, `choices`, `records` | `set` (`statusOnHit` on `items`), `create`, `rename`, `delete`, `restore` |
| **Class descriptions, item help & text banks** | `text` (omit `bank` to list banks; pass `classId` for classes) | `text.set` (`{"classId": 165, "text": "..."}` or `bank` + `id`) |
| **Attacks, spells & battle banners** (element, formula, power, area/strikes, secondary status) | `attacks` (`includeChoices: true`) | `attack.set`, `create` (`kind: "attacks"`), `rename` |
| **Promotions, class families & automatic evolution** | `promotions` | `promotion.set` (`familyId`, `gates`, `createFamily`, `familyLinks`, `automatic`) |
| **Consumable item effects & healing trees** | `consumables.effects` (`includeCatalog: true`), `use.animation` | `consumable.effect.set` (auto-upgrades schema v3 & healing text) |
| **Global rules, XP scale, clock, status strength & leader affinity** | `rules` | `rules.set` (`experienceScalePercent`, `gameRules`, `leaderAffinity`) |
| **Shops & town shop assignments** | `shops`, `world.towns` | `shop.set` (`equipment`, `consumables`, `assignTownId`), `create` (`kind: "shops"`) |
| **World strongholds (morale, population, fort/castle type) & buried treasures** | `world.towns`, `world.scenario` | `world.town.set`, `world.scenario.set` (`siteAllegiance`, `addTreasure`, `setTreasure`) |
| **Campaign world map nodes, roads & icons** | `campaign.map` | `campaign.map.set`, `artwork.import` (`campaignBackground` / `campaignIcon`) |
| **Scenarios, enemy squads, 3×3 formations & AI orders** | `scenarios`, `scenario` | `scenario.set`, `create` (`kind: "scenarios"`) |
| **Neutral encounters & training opponents** | `encounters`, `training` | `encounter.set`, `training.set` |
| **Battlefield terrain painting, boundaries, peaks & city props** | `battlefield` (`includeCityAssets: true`) | `battlefield.set` (`paint`, `moveSite`, `boundary`, `addPeak`, `placeCity`) |
| **Spoken dialogue, cutscenes & story/mission events** | `dialogues` → `dialogue`, `scenes` → `scene` (`includeActions: true`), `events` | `dialogue.set` (`speaker`+`text`, `option1`+`option2`, `source` Serifu tags, `rawHex`), `scene.set` (`insertAction` / `editAction` or raw opcodes), `event.set` |
| **Combat animations** (idle, advance, hit/recoil, guard, dodge, death, weapon layers) | `combat.motions`, `combat.assignments`, `combat.loop` | `combat.replace` (body PNG/ZIP), `combat.weaponLayers`, `combat.copy`, `combat.loop.set` |
| **Portraits, item icons, army sprites, category icons & Sprite Library** | `artwork.export`, `icon`, `sprites`, `sprite.export` | `artwork.import` (quantizes PNGs; auto-isolates shared army classes), `sprite.import` |
| **Reference checks, export issues & desktop UI automation** | `uses`, `issues`, `changes`, `agent.edits` | `--workspace` (`pages`, `openPage`, `navigate`, `controls`, `save`, `export`) |

---

## Essential execution rules

1. **Source ROMs are strictly read-only.** Always pass the clean retail US Rev 0 ROM to `--rom` and any existing project to `--project`. Write saves to `--save-project` and playable builds to a separate `--output` path. Never feed an exported ROM back as the next `--rom` for further editing.
2. **Mutations require a destination or check flag.** Any batch that modifies project state will fail unless you pass at least one of `--save-project PATH`, `--output PATH`, `--build-plan`, or `--build-dir FOLDER`.
3. **`--commands` always takes a JSON array `[...]`.** Even a single operation must be wrapped in `[ ]`. Results appear at the matching index inside the output report's `results` array (`report["results"][i]`).
4. **Unknown parameters are rejected immediately.** Every operation enforces `additionalProperties: false` against `--schema-op OP`. Hexadecimal strings (`"0x80193bc0"`) and integers are accepted interchangeably for addresses, offsets, sizes, and IDs.
5. **Prefer structured operations over raw `domain.set`, and `domain.set` over `patch.put`.** High-level operations (`attacks`, `promotions`, `rules`, `world.towns`, `scenario`, `dialogue`, `consumable.effect.set`, etc.) handle binary layouts, descriptor versions, and cross-table invariants automatically. Never raw-hex-edit over regions managed by editor descriptors; export updates all descriptors and recalculates the CIC-6102 CRC automatically.

---

## Connecting an agent from the desktop app

1. Extract the entire Windows ZIP and open `LordlyCaliber.exe`.
2. Open **File → CLI & agent activity…** and copy the **CLI path** (or one-prompt starter).
3. Paste your prompt to a local coding agent with your clean ROM path (and optional `.json` / `.lcproject` path).
4. Open the saved `.json` file, project folder, or `.lcproject` archive in **Load project file**, or inspect recorded edits in **File → CLI & agent activity…** and **File → Review project changes…**.

### Reporting CLI or editor issues

Tell the user immediately whenever you encounter a CLI error, schema mismatch, or unexpected behavior—even if you find a workaround. Draft a concise report (CLI version, exact command/steps, expected vs actual results, and verified workaround with private paths redacted) and ask:

> Would you like to post this report in Discord yourself, or do you approve me filing it as a GitHub issue?

Only open an issue at `https://github.com/rempred/LordlyCaliber/issues/new` after explicit user approval.

---

## Running commands safely (Python & PowerShell)

Use the bundled standard-library client (`reference/lordly_client.py` in a release ZIP, or `docs/lordly_client.py` in source) to avoid shell quoting, PowerShell UTF-8 BOM pipes, and argument-length limits:

```python
from lordly_client import Client

client = Client(r"C:\LordlyCaliber\LordlyCaliber-cli.exe", r"C:\ROMs\Ogre Battle 64 [!].v64")

# Independent read batch (one failure will not abort sibling reads):
reads = client.read_batch([
    {"op": "records", "table": "classes", "ids": [6], "fields": ["strBase"]},
    {"op": "symbol", "name": "battle_roster_reset_member_fatigue"},
])

# Atomic edit + project save + ROM export:
report = client.request(
    [
        {"op": "set", "table": "classes", "ids": [6], "values": {"strBase": 55}},
        {"op": "attack.set", "id": 5, "powerPercent": 120},
    ],
    save_project="MyMod.lcproject",
    output=r"C:\ROMs\Test\Ogre Battle 64 [!].v64",
)
```

In PowerShell 5.1+, write UTF-8 without BOM to a file and read `--report`:

```powershell
$cli = '.\LordlyCaliber-cli.exe'
$ops = @(
    @{ op = 'records'; table = 'classes'; ids = @(5, 6); fields = @('strBase') }
    @{ op = 'set'; table = 'classes'; ids = @(5, 6); values = @{ strBase = 300 } }
)
$cmdFile = [IO.Path]::GetFullPath('.\commands.json')
$repFile = [IO.Path]::GetFullPath('.\report.json')
[IO.File]::WriteAllText($cmdFile, (ConvertTo-Json -InputObject @($ops) -Depth 100), [Text.UTF8Encoding]::new($false))
& $cli --rom $rom --commands $cmdFile --save-project .\TwoClasses.json --output .\edited.v64 --report $repFile --report-only
if ($LASTEXITCODE -ne 0) { throw "CLI failed; check stderr." }
$report = [IO.File]::ReadAllText($repFile) | ConvertFrom-Json
```

### Pagination & batch modes

- **Ordinary `--commands`:** Transactional and fail-fast. If command `k` fails, all in-memory edits roll back and nothing is written.
- **`--read-batch --commands`:** Rejects any non-read-only op upfront, then runs every read independently, returning `{index, op, ok, result}` or `{index, op, ok: false, error: {code, message}}`.
- **Pagination:** Pass `"page": {"start": 0, "limit": 20}` on any array-returning op (`supportsPage: true` in `--schema`) to receive `{start, total, items}`. `search` and `extension.options` use top-level `start` and `limit`.

---

## Combat animations & universal motion IDs (`0–39`)

Every class battle sheet uses the same universal motion selector IDs (`0–39`), plus per-attack normal and `blocked: true` modes. Query `{"op": "combat.motions"}` for the full list, and `{"op": "combat.assignments", "classId": 8, "side": "player"}` to inspect a class's assigned sequences and formation attacks.

| Motion ID | Name in Editor / CLI | Gameplay role & common synonyms |
| --- | --- | --- |
| `0` | `Idle` | Default standing combat stance (`1`–`4` are idle variations) |
| `5` | `Advance` | Stepping/moving forward before a melee action |
| `8`, `36` | `Battle-end stance`, `Alternate battle-end stance` | Victory / end-of-skirmish pose |
| `11`, `12` | `Return to formation`, `Finish returning` | Retreating back to the formation cell after acting |
| `17`, `18` | `Hit / recoil`, `Recover from hit` | **Struck / hurt / damaged / flinch** reaction on normal hits (`17`) and recovery (`18`) |
| `21`, `22` | `Guard`, `Recover from guard` | Blocking / parrying an incoming strike (`GUARD!`) and recovery |
| `23`, `24` | `Dodge`, `Recover from dodge` | Evading / sidestepping (`MISS!`) and recovery |
| `25`, `26` | `Special hit / recoil`, `Recover from special hit` | Heavy / special / knockback hit reaction and recovery |
| `29` | `Death` | Defeat / collapse animation when HP reaches 0 |
| `32`, `33` | `Paralysis`, `Recover from paralysis` | Stunned/paralyzed loop and recovery |
| `34`, `35` | `Sleep`, `Wake up` | Sleeping loop and waking animation |
| `38`, `39` | `Petrification`, `Recover from petrification` | Stone state and cure recovery |

- **Body-only replacement:** `{"op": "combat.replace", "classId": 8, "side": "player", "motion": 17, "files": ["hit_0.png", "hit_1.png"], "fps": 15, "loop": false}`
- **Copy between classes/sides:** `{"op": "combat.copy", "classId": 165, "side": "player", "motion": 17, "sourceClassId": 8}`
- **Synchronized body + weapon tracks:** `combat.weaponLayers` accepts `body` and/or `weapons` (`[{items: [...], files: [...]}]`).

---

## Tracing game functions, disassembly & RAM globals

1. **Ranked cross-library search (`search`):**
   - `{"op": "search", "query": "damage", "limit": 10}` ranks dedicated `reference/mechanics-*.md` chapters, accepted C functions (`battle_*`, `func_*`), `game/decomp-interest.json` consumer leads, and adaptation aliases first.
   - `{"op": "search", "address": "0x8016c5bc", "space": "ram"}` (or `"space": "rom"`) finds containing C owners, aliases, and overlay placements.
2. **Universal symbol resolution (`symbol`):**
   - Case-insensitive (`func_0019bd14`, `FUNC_0019BD14`, `battle_LeaderBonus`, and unmatched US Rev 0 assembly/data symbols like `func_00219470` or `D_80193BC0`).
   - Multi-function `.c` files resolve each target's **exact** `(romOffset, ramAddress, size)` via `owner.matchedTarget`—never conflating sibling functions.
   - Returns `referencedBy` (linker bindings), `resolved.directCalls` (encoded `JAL`/`J` sites), `resolved.outgoingCalls`, and `resolved.outgoingDataReferences`.
3. **Cross-references & global data accesses (`xrefs`):**
   - `{"op": "xrefs", "name": "D_80193BC0"}` or `{"op": "xrefs", "address": "0x80193bc0", "space": "ram", "size": 4}` scans all placed US Rev 0 code and data regions for:
     - `incomingCalls`: direct `jal`/`j` callers.
     - `incomingDataAccesses`: paired MIPS `%hi/%lo` (`lui` + `lw`/`sw`/`lh`/`sh`/`lb`/`sb`/`addiu`/`ori`) reads, writes, and address loads—even for unnamed BSS globals!
     - `incomingDataPointers`: `.rodata` / `.data` 32-bit pointer words (jump tables and callback arrays).
     - `outgoingCalls` & `outgoingDataAccesses`: everything a function calls or touches in RAM.
     - `coexistence`: `"same-placement"`, `"resident-with-overlay"`, `"disjoint-ram"`, or `"mutually-exclusive-ram-overlap"` so cross-overlay RAM address reuse is immediately visible.
4. **Annotated disassembly (`assembly`, `region`, `--extract-sources`):**
   - `assembly` and `region` resolve `jal` targets to symbol names and pair `%hi/%lo` sequences into `[0x80xxxxxx Symbol+0xoffset]` annotations.
   - `LordlyCaliber-cli --rom game.v64 --extract-sources "OB64 Sources"` writes all 3,379+ matching C files, annotated `.s` assembly files, `matching-c.tsv`, `regions.tsv`, `callees.tsv`, and `assets.tsv` for instant `rg` searches across the entire cartridge.

---

## Custom content & text safeguards

- **Copied class `promotable` default:** `{"op": "create", "table": "classes", "name": "Dark Knight", "template": 6}` defaults `"promotable": false` (matching the `v0.6` desktop editor) so boss/variant copies do not appear in retail class-change menus unless you pass `"promotable": true` or assign a family with `promotion.set`.
- **Soft-deleted custom classes/items:** Unfiltered `records` calls omit soft-deleted custom rows by default; pass `"includeDeleted": true` or explicit `"ids"` to inspect them (`"deleted": true`). Use `delete` and `restore` to manage lifecycle safely (`delete` reports `deletionUses` blockers if still referenced).
- **Custom class descriptions (`classId >= 165`):** Raw `"bank": "classes"` indices `165..224` hold retail UI system strings; custom class `N >= 165` stores its description at `N + 60`. Always pass `{"op": "text.set", "classId": 165, "text": "..."}` (or `"bank": "classDescriptions", "id": 165`), which computes the exact index and guards `165..224` automatically.

---

## Authoring C & assembly patches + `routine.check`

1. **Choose the smallest sound patch mechanism:**
   - **Matched single-entry C/ASM owner:** `{"id": "my_patch", "owner": "func_000424bc", "language": "c", "source": "..."}` (case-insensitive `owner`; resolves headers—including relative `src/` and `third_party/` headers—bindings, address, size, and `expectedSha256` automatically).
   - **Explicit ROM/RAM range:** `offset`, `address`, `size`, `expectedSha256` (hex strings or integers), plus `entry` for C. Never enlarge an allocation into neighboring code.
   - **Active managed C module:** Discover active feature modules with `{"op": "extension.options", "residency": "permanent", "details": true}`, then supply `module` and `expectedSourceSha256` while preserving all `preserveEntries`. See [agent-extension-selection.md](agent-extension-selection.md).
2. **Preflight with `patch.check`:**
   - Works on **both** fixed-allocation patches and `module` replacements without mutating the project, returning emitted bytes, headroom, diagnostics, and annotated disassembly.
   - Handwritten MIPS assembly patches run with assembler reordering disabled; include explicit branch/jump delay slots (`.set noreorder`).
3. **Verify isolated integer behavior with `routine.check`:**
   - Pass `"candidateRom": "exported.v64"` **or** `"useProjectBuild": true` (builds the current in-memory project automatically!) with bounded test `cases`. See [agent-routine-check.md](agent-routine-check.md) and the runnable [agent-patch-example.py](agent-patch-example.py). Always verify final gameplay paths in the exported ROM.

---

## Operating the headless desktop `--workspace`

Run `LordlyCaliber-cli --rom <rom> [--project <project>] --workspace -` (or a `.jsonl` script file, or `with client.workspace() as ws:` in `lordly_client.py`). The first stdout line is `{"ready": true, "protocol": 1, ...}`, followed by one JSON reply per JSON-Lines command.

### `v0.6` top-level workspace tabs (`pages` / `openPage`)

1. `Classes` (`Class Roster`, `Movement Types`)
2. `Attacks and Effects`
3. `Items and Shops` (`Equipment`, `Consumables`, `Shops`)
4. `Combat Animations`
5. `Sprites and Portraits` (`Portraits`, `Army sprites`, `UI and Icons` → `Item icons` / `Class category icons` / `Attack names`, `Shared actor sprites`, `Sprite and Effect Library` → `Artwork` / `Effects`)
6. `World and Scenarios` (`World Map`, `Scenarios`, `Neutral encounters`)
7. `Story and Cutscenes` (`Flow`, `Branches`, `Event rows`, `Cutscenes`, `Dialogue`, `Names and Descriptions`)
8. `Rules and Balance`
9. `Playtest and Saves` (`Quick Playtest`, `Save and Army Editor`)

### Key workspace commands

- `pages` / `{"op": "openPage", "path": ["Items and Shops", "Consumables"]}`: discover and switch tabs.
- `{"op": "navigate", "location": {"editor": "...", "id": 1, "child": -1, "key": ""}}`: jump directly to any location returned by `uses` or `issues` (`classes`, `items`, `consumables`, `attacks`, `shops`, `scenarios`, `town`, `battlefield`, `dialogue`, `scene`—accepts either `selector` or `resourceKey`—`Consumable effects`, `Dialogue`, `Scenario events`, `Movement types`, `Names and Descriptions`, `Rules and Balance`, etc.). Invalid locations or unmatched IDs return `{"ok": false, "error": "..."}` cleanly without modal hangs.
- `controls`, `inspect`, `items`, `menuItems`, `cell`, `select`, `expand`, `edit`, `activate`, `setValue`, `image`, `click`, `key`, `drag`: inspect and drive any Qt control or canvas (`--schema-op workspace` lists exact request fields; `select` / `cell` / `edit` accept `"index": [row]`, `"index": row`, `"row": row`, or `"path": [row]`).
- `{"op": "save", "path": "MyMod.lcproject"}`: save the open workspace project.
- `{"op": "export", "path": "C:/ROMs/Test/edited.v64", "buildPlan": false}`: build and export the current workspace snapshot synchronously without opening a file dialog.
