[Game systems index](game-systems.md)

# Item drops

Technical reference for the four independent item-acquisition pipelines in *Ogre Battle 64* (US Rev 0): per-squad `ESET` battle drops (`0x801936B8`), scenario-clear boss fallback (`func_001390f0`), buried map treasures (`world.scenario`), and class-indexed wild-monster drops (`0x00142258`).

## Four Separate Drop Pipelines

Do **not** edit `enemydat` squad templates or class records expecting mission squad drops to change—each source has its own table and CLI operation:

| Drop Source | Backing Table & Address Space | Namespace Encoding | CLI Operation |
|---|---|---|---|
| **1. Enemy Squad Drop** | `ESET` Section 1 bytes `10..12` -> staged at `RAM 0x8019367C + sourceId * 2` (`slot 0 = 0x801936B8` for `sourceId 0x1E`) | `u16BE`: `0x8000 \| equipId` (when `byte 10 != 0`), else `consumableId` (`0x0000` = none/consumed) | `scenario` / `scenario.set` (`squad`) |
| **2. Mission-Clear Boss Drop** | Same `0x801936B8` slot `0` (`sourceId 0x1E`, plus `0x1F` on 2-boss Latium keys `45`/`46`) | Same `0x8000` bit-15 split | `scenario` / `scenario.set` |
| **3. Buried / Map Treasure** | Per-scenario treasure table (`flagId`, `x`, `z`, `itemId`, `table`) | Separate equipment/consumable flag | `world.scenario` / `world.scenario.set` (`addTreasure`, `setTreasure`, `removeTreasureRow`) |
| **4. Wild Monster Drop** | `35` active 8-byte class rows at `z64 0x00142258` (`Scenario RAM 0x801EDB18`) | 3 `u16BE` slots per class (`0x8000` = equipment, clear = consumable) | `encounters` (`includeRewards: true`) / `encounter.set` (`customSquad` or weighted rewards) |

*(Story/cutscene item grants use a fifth path: event-VM `func_00046854` opcodes edited via `events` / `event.set`.)*

## 1 & 2. Enemy Squad & Boss Drops (`func_001960A8`, `func_00102fa0`, `func_001390f0`)

1. **Staging on Scenario Load (`func_001960A8`, z64 `0x00196E24..0x00196E6C`)**:
   - Reads each `ESET` Section 1 row (`sourceId >= 0x1E`) and writes `(dropFlag ? 0x8000 : 0) | rawDropId` into `0x8019367C + sourceId * 2` (`0x801936B8 + (sourceId - 0x1E) * 2`).
2. **Normal Non-Boss Squad Defeat (`80%` Roll)**:
   - When a non-boss enemy squad (`sourceId > 0x1E`, excluding 2nd boss `0x1F` on keys `45`/`46`) has its leader killed and its drop slot is nonzero:
   - Rolls **`(rand() % 100) < 80` (`80%` drop rate)**! On pass, stages the `u16` value into notification queue `0x801F0B50` (`func_00132B80` / `func_001AFB74`), increments inventory (`func_00130E60`), and clears the `0x801936B8` slot to `0x0000`. On the `20%` miss, no item drops.
3. **Boss Squad Guarantee (`100%`, Mission-Clear Settlement `func_001390f0`)**:
   - Boss slot `0x1E` (and `0x1F` on keys `45`/`46`) bypasses the mid-mission `80%` roll; `func_001390f0` awards any remaining unconsumed boss slot deterministically (`100%`) at mission completion (`state 0x1B`).

## 3. Buried Map Treasures (`func_00101ddc` / `func_00119454` / `func_0012DA10`)

- Each scenario maps a list of coordinate-triggered hidden treasures `(x, z, flagId, item)` checked when a player squad stops/marches within radius of `(x, z)` (`func_0012DA10` / `func_00119454`).
- Discovering a treasure sets persistent story flag `flagId` (so each buried item can only be found once per campaign, including Area Investigation revisits!). `world.scenario` reports `availableTreasureFlags` (`e.g., 231..255`) for adding new treasures without colliding with story flags.

## 4. Wild Monster Drops (`z64 0x00142258` & `func_00130E60`)

- **Table Layout (`z64 0x00142258`, Rev 1 `0x00142278`, Scenario RAM `0x801EDB18`)**: 35 active 8-byte rows (`[0x00, classId, u16BE slot0, u16BE slot1, u16BE slot2]`) followed by zero sentinels.
- **Retail Selection**: Defeating a wild monster squad (`func_0020BF6C != 0`, not recruited and not fled) looks up the defeated creature's `classId` and picks one of the 3 reward slots uniformly via **`RNG % 3`** (`0x0000` = no drop).
- **Inventory Grant (`func_00130E60`)**: Tests `reward & 0x8000`:
  - Nonzero -> increments `totalOwned` in equipment registry `0x80196B00` (capped at `99`).
  - Zero -> increments `totalOwned` in consumable list `0x80193AC0` (inserting into first empty slot of 40 if new, capped at `99`).

## Modder reference

### Structured CLI & Editor Operations
- **Inspect & edit enemy squad drops**:
  - `{"op": "scenario", "key": 1}` -> edit drop fields on deployment rows via `{"op": "scenario.set", "key": 1, "squad": {"row": 0, ...}}`.
- **Inspect, add, edit, or remove buried map treasures**:
  - `{"op": "world.scenario", "key": 1}`
  - `{"op": "world.scenario.set", "key": 1, "setTreasure": {"row": 0, "table": "items", "itemId": 19, "x": 101, "z": 72, "flagId": 13}}`
  - `{"op": "world.scenario.set", "key": 1, "addTreasure": {"table": "consumables", "itemId": 10, "x": 140, "z": 120, "flagId": 231}}`
- **Inspect & edit wild-monster class rewards and custom-squad victory drops**:
  - `{"op": "encounters", "pool": 1, "includeRewards": true}`
  - `{"op": "encounter.set", ...}` (supports weighted 3-slot class rewards and per-custom-squad victory drops via `game/encounters/rewards-hook-0.s` & `custom.c`).

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Scenario RAM | Role |
|---|---|---:|---:|---|
| `func_001960A8` | `game/accepted/library/src/lib/func_001960A8.c` | `0x001960A8` | loader | Unpacks `ESET` Section 1 drops into `0x8019367C + sourceId * 2` |
| `func_00102fa0` | `game/accepted/library/src/lib/func_00102fa0.c` | `0x00102FA0` | `0x801AE860` | Scenario battle-return dispatcher & drop trigger |
| `func_00130E60` | `game/accepted/library/src/lib/func_00130E60.c` | `0x00130E60` | `0x801DC720` | Resolves `0x8000` namespace bit and adds item to `0x80196B00` or `0x80193AC0` |
| `func_00130794` | `game/accepted/library/src/lib/func_00130794.c` | `0x00130794` | `0x801DC054` | Creature drop table (`0x801EDB18`) lookup & `RNG % 3` picker |
| `func_001390f0` | `game/accepted/library/src/lib/func_001390f0.c`, `game/tools/goth-settlement.c` | `0x001390F0` | `0x801E49B0` | Mission-clear boss drop (`0x1E` / `0x1F`) settlement |
| `func_00119454` / `func_0012DA10` | `game/accepted/library/src/lib/func_00119454.c`, `func_0012DA10.c` | `0x00119454`, `0x0012DA10` | `0x801C4D14`, `0x801D92D0` | Map treasure discovery check & coordinate proximity |
| `func_00132B80` / `func_001AFB74` | *(ASM only)* | `0x00132B80`, `0x001AFB74` | `0x801DE440`, overlay | Notification queue (`0x801F0B50`) staging & popup |

### Verification & Edge Cases
- **Consumable Inventory 40-Slot Full Drop Loss**: `0x80193AC0` holds at most `40` distinct consumable IDs (`total` retail consumables = `44`); if all 40 slots are occupied by other IDs, a newly dropped consumable ID has no free slot.
- **Cold Load vs Savestate Drop Edits**: `0x801936B8` is populated once during scenario entry (`func_001960A8`). Loading an in-scenario savestate keeps old RAM drop slots until the scenario is re-entered!
