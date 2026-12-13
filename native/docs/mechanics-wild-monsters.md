[Game systems index](game-systems.md)

# Wild monsters and recruiting

Technical reference for neutral walk-step encounter dispatch (`func_0013c060`), global & terrain rate tables (`0x00141E80..0x00142257`), transient materialization (`func_0023B048`), `Talk` persuasion & leader affinity (`battle_update_persuasion_sequence` / `func_00214750` / `battle_roll_persuasion_outcome`), HP retreat (`battle_actor_can_trigger_persuasion`), and custom neutral squads (`encounters` / `encounter.set`) in *Ogre Battle 64* (US Rev 0).

## Walk-Step Encounter Pipeline (`func_0013c060`)

Accepted pure-C `func_0013c060` (z64 `0x0013C060`, Scenario RAM `0x801E7920`) runs on scenario map updates:

1. **Scenario Pool Gate**: Reads `neutralBase = u8[z64 0x0013C558 + 12 * stagedScenarioKey]`. Exits if `neutralBase < 3`; otherwise `pool = neutralBase - 3` (`1..45` in `encounters` CLI, `z64 0x00141ED4 + (pool - 1) * 20`). Also exits if enemy squad slot `49` (`0x801976BA & 1`) or scratch character `95` (`0x801968BD`) is occupied!
2. **Global Rate Roll (`divisor = 72000`)**:
   - **In-Scenario Mission** (state bit `17` clear): `(RNG % 72000) <= 10` -> **`11 / 72000`** (`alternatePassCount: 11`).
   - **Area Investigation** (state bit `17` set): `(RNG % 72000) <= 50` -> **`51 / 72000`** (`normalPassCount: 51`, ~`4.6×` more frequent).
3. **Advancing Candidate & Terrain Roll**: Shuffles up to 30 player squads, testing only squads actively advancing along a route (`(flags & 0x60011) == 0x40011` from `func_0012D170`; stationary/resting squads never trigger encounters!). Looks up terrain byte (`0x00..0x1F`) in rate table `z64 0x00141E80` (`RAM 0x801ED740`) and 1-based slot table `z64 0x00141EA0` (`RAM 0x801ED760`):

| Terrain Slot (`0..9`) | Terrain Byte | Retail Rate (`RNG % 100 < rate`) | With **Decoy Cap (`0x00F2`)** (`rate * 2`) |
|---:|---:|---:|---:|
| `0` Plains / Roads | `0x01` | `10%` | `20%` |
| `1` Plains | `0x03` | `15%` | `30%` |
| `2` Barrens | `0x04` | `30%` | `60%` |
| `3` Forests | `0x05` | `40%` | `80%` |
| `4` Marshes | `0x06` | `30%` | `60%` |
| `5` Highlands | `0x07` | `50%` | `100%` |
| `6` Snowy Plains | `0x0B` | `5%` | `10%` |
| `7` Snowy Barrens | `0x0C` | `35%` | `70%` |
| `8` Snowy Forests | `0x0D` | `45%` | `90%` |
| `9` Snowy Highlands | `0x0E` | `55%` | `110%` (`100%`) |

*(All other terrain bytes—water, cities, bridges, cliffs—have lookup `0` and never spawn encounters.)*

4. **2-Byte Class Pair Pick**: Reads `[firstClassId, secondClassId]` at `pool` + `terrainSlot * 2`, picks one byte via `RNG % 2`, and spawns if nonzero (marker `46`, `0x100 + classId` -> materialized by `func_0023B048` into transient squad `49..30` at shared scenario neutral level `0x801936AC`).

## `Talk` Persuasion, Leader Affinity, and Temperament (`battle_update_persuasion_sequence` / `battle_roll_persuasion_outcome` / `func_00214750`)

- **Command Cost (`func_00215CF0`)**: Available in combat slot `0` when `func_0020BF6C() != 0`; costs **`1` bar segment (`260` pts)** and enters combat phase `6` (`battle_update_persuasion_sequence`).
- **Talker & Target**: Talker is the first living, unpetrified player actor with leader `flag 0x200`; target is the first living, unpetrified, awake, unparalyzed wild monster.
- **Exact Persuasion Formula (`battle_roll_persuasion_outcome` & 4-byte class behavior resource `0x0031D32C` / `z64 0x008B15AC`)**:
  ```text
  affinity = func_00214750(talkerClass, targetClass)          # 80 / 60 / 30 / 0
  score    = affinity + abs(row.b1 - (float)hp / maxHP) * 50.0f

  if (rand() % 100) < trunc(score):                           # Result 0: JOINS!
      battle_recruit_side_one_member() -> copies 52B monster into first free player slot 1..99 (roster < 94 limit)
  else if (rand() % 100) < row.b3:                            # Result 2: REFUSED ("was not persuaded")
      func_00232280() -> monster moves to front & regains all spent attacks (+0x6C)!
  else:                                                       # Result 1: FLEES / ENDS (phase 11, no drops/XP)
  ```
  - **Leader Rank Affinity (`func_00214750`)**: Reads class rank pairs from `0x008B15AC`: equal rank = **`80`** (e.g., Beast Master <-> Beasts, Dragon Master <-> Dragons, Enchanter <-> Golems), rank diff `1` = **`60`** (e.g., Beast Tamer / Dragon Tamer / Doll Master), talker rank `99` (**Princess `0x21`, Vampire `0x2B`**) = **`60` against everything**, all other non-zero leaders = **`30`**.
  - **Monster Temperament (`row.b1` & `row.b3`)**:
    - `row.b1 == 1` (**Weakened / Prideful**, most monsters): `(1 - HP/maxHP) * 50` -> lower HP increases `score` up to **`+50%`** at `1` HP!
    - `row.b1 == 0` (**Unhurt / Friendly**, e.g., Fairy / specific beasts): `(HP/maxHP) * 50` -> full HP gives **`+50%`**, while damaging the monster **lowers** `score`!
    - `row.b3` (**Patience**, `0..100`): Chance the monster stays in battle instead of ending combat after a failed `Talk` roll.

## Wild Monster HP Retreat (`battle_actor_can_trigger_persuasion`)

Checked between rounds (not random!): reads `row.b2` (`classCutoff`) from resource `0x0031D32C` and retreats iff `floor(currentHP * 100 / maxHP) <= classCutoff` (ending combat with no drop).

## Custom Multi-Member Neutral Squads (`encounter.set` `customSquad`)

The editor's `OBNT` v5 extension (`game/encounters/custom.c`, US Rev 0) keys custom 2..5-member neutral squads by `(scenarioKey, terrainSlot)` without affecting other scenarios that share the retail pool slice, supporting custom cohorts, compatible equipment overrides, custom `Talk` base + 3 leader-class bonuses (including full-roster slot-0 corruption protection!), custom HP retreat threshold, and custom victory drops.

## Modder reference

### Structured CLI & Editor Operations
- **Inspect scenario encounter pools (`1..45`), global rates, persuasion groups & class rewards**:
  - `{"op": "encounters", "pool": 1, "includePersuasion": true, "includeRewards": true}` *(Note: `pool` is `1..45`, or omit `pool` for all; `encounters` does not take `page`!)*
- **Edit global rates, terrain rates, retail 2-class pool pairs, or custom neutral squads**:
  - `{"op": "encounter.set", "globalRate": {"normalPassCount": 51, "alternatePassCount": 15, "divisor": 72000}}`
  - `{"op": "encounter.set", "terrain": {"slot": 5, "rate": 60}}`
  - `{"op": "encounter.set", "poolSlot": {"pool": 1, "slot": 2, "firstClassId": 69, "secondClassId": 56}}` (`pool` `0..44` in `poolSlot`—check `schema` for `encounter.set`!)
  - `{"op": "encounter.set", "customSquad": {...}}` / `{"op": "encounter.set", "removeCustomSquad": ...}`
- **Combat leader-to-monster stat/accuracy bonus (`+10%`/`+15%`, distinct from `Talk` rank!)**:
  - `{"op": "rules.set", "leaderAffinity": {"rows": {"9": [15, 12, 12, 12]}}}` (or single-cell `{"leader": 9, "group": 0, "strength": 15}`, or full `{"version": 2, "groups": [...], "rows": {...}}` from `rules`; `game/tools/leader-affinity.c`).

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `func_0013c060` | `game/accepted/library/src/lib/func_0013c060.c` | `0x0013C060` | `0x801E7920` | Walk-step encounter dispatcher, global & terrain rolls, Decoy Cap `0xF2` |
| `func_0023B048` | `game/accepted/library/src/lib/func_0023B048.c` | `0x0023B048` | overlay | Materializes transient neutral squad (`49..30`) at level `0x801936AC` |
| `battle_update_persuasion_sequence` | `game/accepted/library/src/battle/battle_update_persuasion_sequence.c` | `0x00219A14` | `0x801D6744` | Phase-6 `Talk` owner, recruitment/refusal/flee dispatch |
| `func_00214750` / `battle_roll_persuasion_outcome` | `game/accepted/library/src/lib/battle_roll_persuasion_outcome.c` | `0x00214750`, `0x0021495C` | `0x801D1480`, `0x801D168C` | Talker-monster rank affinity (`80/60/30`) & `score` / `patience` rolls |
| `battle_recruit_side_one_member` | `game/accepted/library/src/battle/battle_recruit_side_one_member.c` | `0x002142C4` | `0x801D0FF4` | Copies recruited 52B monster record into player roster `1..99` |
| `battle_prioritize_side_one_row` | `game/accepted/library/src/battle/battle_prioritize_side_one_row.c` | `0x00232280` | `0x801EEFB0` | Refused-`Talk` monster front-move & spent-action (`+0x6C`) reset |
| `battle_actor_can_trigger_persuasion` | `game/accepted/library/src/lib/battle_actor_can_trigger_persuasion.c` | `0x00214BDC` | `0x801D190C` | Monster HP-cutoff retreat predicate |
| `func_0021B894` | `game/accepted/library/src/battle/func_0021B894.c` | `0x0021B894` | `0x801D85C4` | Post-battle transient neutral record & scratch-character cleanup |
| `encounters/custom.c` | `game/encounters/custom.c` | relocated | relocated | Editor custom neutral-squad runtime (`OBNT` v5) |

### Verification & Edge Cases
- **Enemy Slot `49` Occupation Suppresses All Random Encounters**: If a custom `ESET` scenario occupies `sourceId == 0x31` (`49`), `func_0013c060` sees `0x801976BA & 1` and exits before rolling! Keep `ESET` `sourceId <= 0x30` (`48`) on maps that use random encounters.
- **Shared Retail Pool Slices vs Custom Squads**: Editing a retail `poolSlot` changes every scenario whose metadata points to that slice, whereas `customSquad` keys by exact `scenarioKey`.
