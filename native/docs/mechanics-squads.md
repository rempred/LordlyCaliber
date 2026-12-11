[Game systems index](game-systems.md)

# Squads, Legions, and enemy groups

Technical reference for player/enemy squad structures, 3×3 formation & Large-unit adjacency, `leadership` (`No` / `Yes` / `Centurion`), Soldier groups, Legion organization, movement priority/terrain tables, and ESET enemy AI/dormancy/aggro in *Ogre Battle 64* (US Rev 0).

## Squad Record Layouts & Capacity

- **Persistent Squad Table (`0x801971F0`, stride `25` / `0x19` bytes)**:
  - Indices `0..29`: 30 battery-saved player squads (`deploymentLimit` defaults to `10` active on map at once; editable `1..20` via `rules.set` `gameRules.deploymentLimit`).
  - Indices `30..49`: 20 transient scenario enemy/neutral map-unit squads (`sourceId` `0x1E..0x31`).
  - Offsets: `+0x01` flags (`0x01` occupied, `0x02` Legion lead squad, `0x80` deployed), `+0x02..+0x06` 5 member IDs (`0` empty, `1..99` character ID, `100..219` Soldier group ID), `+0x07..+0x0B` paired 0-based grid cells (`0..8`), `+0x0C` Unity (`0..100`), `+0x0D..+0x16` 10 carried consumable IDs (5-bit packed in battery save -> IDs `0..31`), `+0x17` tactic (`0..3`), `+0x18` derived movement type (`1..7`).
- **Active Army Menu Copy (`*(0x80196AF8) + 0x117C`, stride `54` / `0x36` bytes)**: `+0x03` leader cell (`0..8`), `+0x04..+0x0C` 9-cell member array (`0xFF` empty), `+0x0D` saved index, `+0x1D` movement type, `+0x1E` tactic, `+0x1F` Unity, `+0x20` carried-item capacity (`sum(class.B59)` across members, max `10`), `+0x22..+0x34` 10 carried item `u16` slots.

## 3×3 Grid, Size Cost, and Large-Unit Adjacency (`func_000c2530`)

Saved formation cells use 0-based indices (`UI label - 1`):

```text
Back row   (row 0):  [2 Left]  [1 Center]  [0 Right]
Middle row (row 1):  [5 Left]  [4 Center]  [3 Right]
Front row  (row 2):  [8 Left]  [7 Center]  [6 Right]
```

- **Slot Capacity (`class_get_unit_size`)**: Resolves effective `unitSize` (`class nameOff+4`, via `B57` class-copy rule). `0` (Soldier) and `1` (Regular) cost **1** formation slot (Soldier `0` is coerced to `1` in Army placement `0x000C2FEC`); `2` (Large: Dragons, Wyrms, Griffins, Hellhounds, Golems, Giants) costs **2** slots. Total squad cost must be `<= 5` (`<= 4` characters when 1 Large unit is present; `<= 3` characters when 2 Large units are present).
- **8-Neighbor Large Exclusion (`func_000c2530`, z64 `0x000C2530`, Army RAM `0x801D5AD0`)**: Checks bitmask `D_801EF474[pos]` and offsets `D_801EF480[0..7]` around `pos`. A Large unit cannot share any orthogonal **or diagonal** neighbor with *any* other squad member, nor can any unit be placed adjacent to an existing Large unit. Consequently, cell `4` (Middle-Center) with a Large unit blocks all 8 other cells (leaving a solo Large monster), while corner cells (`0, 2, 6, 8`) block only 3 neighbors.

## Leadership, Centurions, and Soldier Groups (`class_get_leadership`)

`class_get_leadership(primary, secondary)` (z64 `0x00043DC4`, Resident RAM `0x8016DEC4`) reads class byte `nameOff+6` (`classes.leadership`, via `B57` match):

| `leadership` Value | Label | Squad Leader? | Legion Commander? | Retail Classes & Special Rules |
|---:|---|---|---|---|
| `0` | **No** | No (`func_000C01DC` returns error `9`) | No | Fighter (`2`), Amazon (`4`), Soldier (`1`), Witch (`16`), Undead (`45..48`), Beasts/Dragons/Golems |
| `1` | **Yes** | Yes (can lead 1 squad of up to 5 slots, including up to 4 Soldier groups) | No (`func_000bcc28` / `func_000be820` require `== 2`) | Promoted human classes (`Knight` `5`..`Princess` `33`), Hawkman/Vultan/Raven, Angel Knight/Seraph, Lich, Vampire |
| `2` | **Centurion** | Yes | **Yes** (can command a Legion) | Generic Centurion (`34` M, `35` F), Princess (`33`), Magnus (`82` Vanguard, `83` General), Dio (`85`), Leia (`87` Rune Knight), Destin (`88`), Debonair (`89`), Europea (`94`), Deneb (`163`), Ankiseth (`97`), Richard (`102`), Vanity (`108..110`), Daemon (`116`, `159`) |

- **Fixed Leaders (`game/army/leader.c`, z64 `0x000BEA34`)**: Primary classes `81..83` and `163` (Magnus story identities) cannot be removed from leadership or disbanded.
- **Soldier Groups (`memberId` `100..219`, `game/army/soldier_reserve.c`)**:
  - Pool of 120 group slots: current HP `u16BE` at `0x80190F84 + (id - 100) * 2`, companion status `u8` at `0x80191074 + (id - 100)`, max group HP `u16BE` at `0x80190F82`, unassigned reserve `u8` at `0x80190F80` (max `200`).
  - Creating a Soldier group consumes `n = min(reserve, 3)` Soldiers and sets group HP to `maxHP` (`n == 3`) or `n * floor(maxHP / 3)` (`n in {1, 2}`). Disbanding returns `1..3` Soldiers via repeated subtraction of `floor(maxHP / 3)`.
  - **Centurion Soldier Visual Latch**: In `battle_roster_build_scene_actors.c`, when the squad leader (`flag 0x200`) has `class_get_leadership(...) == 2`, `latch = 1` sets `battle_flags |= 0x400` on every Soldier group in that squad, switching Soldiers to the alternate Legion/Centurion palette.

## Legions (`0x801969B8`, 10 × 11-Byte Descriptors)

Player Legions and enemy route-groups share the 10-entry descriptor table at RAM `0x801969B8` (stride `11` bytes; saved player order list at `0x80193AB0` packs up to **6** player Legions in 3-bit slots):

| Offset | Field | Player / Enemy Rule |
|---:|---|---|
| `+0` | Group / Legion ID | `1..6` for player Legions (`func_000DA69C`). |
| `+1` | State flags | Bit `0x01` active. |
| `+2..+6` | Up to 5 squad indices (`0xFF` empty) | `+2` is the **Command (lead) squad** (`saved squad +1` also gets `0x02`); `+3..+6` are up to 4 follower squads. |
| `+7` | Init state | `0` on creation. |
| `+8` | Formation pattern | `1`..`8` (player default `1`; dormant enemy camps often `5`). |
| `+9` | Aggregate movement type | Derived across all member squads via `func_000BD26C` -> `army_resolve_squad_movement_type`. |
| `+10` | `11 - squadCount` | Packed in 3 bits (`& 7`) in battery saves. |

### Exact Retail Legion Mechanics & Limits
1. **Commander Requirement (`func_000bcc28` / `func_000be820`)**: Lead squad `+2` must have a living, unpetrified leader with `leadership == 2`.
2. **Soldier-Supported Follower Capacity (`army_org_count_squad_soldier_slots`, z64 `0x000BBB34..0x000BBB9C`)**: Counts occupied Soldier group slots (`memberId >= 100`) in the **command squad (`+2`)**! `maxSquadsInLegion = 1 + commandSquadSoldierGroups` (`0` Soldiers = lone command squad only; `4` Soldier groups around the Centurion = full `1 + 4 = 5` squads). Removing a Soldier group when followers exceed remaining capacity is refused until a follower detaches.
3. **Soldier Graduation Suppression**: In `battle_set_result_phase`, the lead squad (`record[+2]`) of any active Legion at `0x801969B8` never gains Soldier graduation progress (`+0x37`), preserving the Soldier groups that support follower squads! Follower squads (`+3..+6`) still graduate Soldiers normally.
4. **Stage-Map Active Legion Gate & Charge Support Attack (`stage_check_active_legion_support` -> `battle_get_active_side_legion_desc` -> `battle_count_legion_support_soldiers` / `battle_schedule_legion_support_attack`)**:
   - Followers project rotating formation offsets (`deltaX`, `deltaZ` scaled by `0.8`) around the anchor squad (`+2`) and march at the Legion's slowest priority movement type (`+9`).
   - On stage clash (`stage_prepare_battle_clash`), `stage_check_active_legion_support` sets `g_battle_side0_source.flags |= 0x01` (side 0) / `g_battle_side1_source.flags |= 0x01` (side 1) iff the unit is in a Legion (`0x0040`), the Commander is alive (`!(flags & 0xC000)`), the unit is not garrisoned (`!(flags & 0x1000)`), `pattern != 0` (not Dispersed), and Euclidean stage distance `<= 1.04f` (`D_801F6CD0`).
   - When a **subordinate squad (`legion[2] != group_index`)** fights with `flags & 0x01`, `battle_count_legion_support_soldiers` counts standing Soldiers (`0..12` across `1..4` teams) in the **Commander's anchor squad (`legion[2]`)**, `battle_choose_legion_support_first_side` breaks two-sided Charge ties by higher Commander `INT` (`+0x20`), and `battle_schedule_legion_support_attack` (called by `battle_build_command_stream` after Round 1 and Round 2, gated once per encounter by `g_battle_command_stream->field82E` bits `0x01`/`0x02`) spawns `1..4` temporary Soldier teams (`0x3B` spawn -> `0x3C` move -> hits scaled by `(((enemies + 5) / (2 * enemies)) * soldiers) / 12.0f * battle_resolve_single_attack_amount(...)` -> `0x3D` despawn; `func_0021D430` preserves `field82E` across Interrupt Commands). Retail applies **no** Legion modifier to Unity (`func_0022F580`) or XP (`func_002190AC`).

## Movement Types & Priority Reducer (`army_resolve_squad_movement_type`)

Per-member movement (`class_get_movement_type`) reads `class B32` (`classes.moveType`, via `B57` rule; Soldiers read character `0`). Squad movement (`army_org_get_squad_movement_type` Army / `stage_squad_get_movement_type` Scenario) and Legion movement (`func_000bd26c`) pass up to 5 movement types into `army_resolve_squad_movement_type`, which returns the **first present type** in `D_80186FBC` (z64 `0x0005CEBC`):

```text
Priority order (first match wins):  7 (Immobile) -> 2 (Plain) -> 6 (Marsh) -> 3 (Forest) -> 5 (Snow) -> 4 (Mountain) -> 1 (Sky)
```

- **One non-Sky member grounds a Sky squad**: `Sky` (`1`) is last in priority, so a squad only flies if *every* member is `Sky` (`1`).
- **Daytime Vampire Coffin (`stage_update_day_night_class_forms`)**: Swaps secondary class `0x2B <-> 0x2C` (`0x5F <-> 0x60` Biske) at `06:00`/`18:00` and recomputes `squad +0x18` via `stage_squad_get_movement_type`. Because Coffin (`0x2C`) has `moveType == 7` (`Immobile`), any squad containing a daytime Vampire becomes `Immobile` (`7`)—halting map movement and winning `Immobile` battle tiebreaks!

## Enemy Deployments (`ESET`), Nodes, Dormancy, and Aggro

Each scenario selects one of 63 `ESET` archives (`752..814`):
- **Header (`16B`)**: `+0x04` Section 2 offset, `+0x06` Section 3 offset, `+0x08` enemy `baseLevel`, `+0x0E` Section 1 squad count (`<= 20`, `sourceId` `0x1E..0x31`).
- **Section 1 (`18B` per squad)**: `+0` `sourceId`, `+1..2` 1-based `enemydat` template ID, `+3..4` placement, `+6` initial Section 2 `startNode`, `+8` 1-based tactic (`1..4`), `+10..12` drop flag & ID, `+13..15` supply presets, `+16..17` route-group link & pattern (`0x801969B8`).
- **Section 2 (`18B` movement nodes at `0x801F0EBE`, IDs `0x04..0x13`)**:
  - `Kind 0` (Direct order): Sets movement mode (`+0x91`: `0` Direct, `1` Hit & Run, `2` Evasion) and wait/aggro mode (`+0x92`: `0` Guard/no proximity scan, `1` Initiate proximity aggro via `eset_apply_section2_node`, `2` Retreat).
  - `Kind 1` (Waypoint): Sets fixed waypoint (`+0x28..+0x30`); proximity aggro (`+0x4C..+0x54`) can temporarily divert an `Initiate` squad.
  - `Kind 2` (Dormant gate): Clears active flag `0x01` on load; wakes via `func_00121DA8` when its Section 3 condition (`10B` rows at `0x801F0E19`: rectangle, site flag, unit count, event bit) resolves a valid `nextNode`.

## Modder reference

### Structured CLI & Editor Operations
- **Class size, leadership, movement & carry capacity**: `{"op": "set", "table": "classes", "ids": [2], "values": {"unitSize": 1, "leadership": 1, "moveType": 2, "itemCapacity": 2}}` (`leadership`: `0` No, `1` Yes, `2` Centurion; `unitSize`: `0`/`1` Regular, `2` Large; `moveType`: `1..7`).
- **Movement priority order, speed & 32-entry terrain costs**: `{"op": "domain", "name": "movementTypes"}` and `{"op": "domain.set", "name": "movementTypes", "value": {"priority": [7,2,6,3,5,4,1], "types": {...}}}` (compiles `game/movement/*.c`).
- **Deployment limit (10 -> up to 20 player squads)**: `{"op": "rules.set", "gameRules": {"deploymentLimit": 20}}` (installs `game/scenarios/capacity/*.c`).
- **Scenario enemy squads, base level & templates**: `{"op": "scenario", "key": 1}` and `{"op": "scenario.set", "key": 1, "baseLevel": 4, "squad": {"row": 0, ...}, "addSquadTemplateRow": {...}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `class_get_leadership` | `game/accepted/library/src/lib/class_get_leadership.c` | `0x00043DC4` | `0x8016DEC4` | Class `leadership` getter (`0` No, `1` Yes, `2` Centurion) |
| `class_get_unit_size` | `game/accepted/library/src/lib/class_get_unit_size.c` | `0x00043D1C` | `0x8016DE1C` | Class `unitSize` getter (`0`/`1` Regular, `2` Large) |
| `func_000c2530` | `game/accepted/library/src/lib/func_000c2530.c` | `0x000C2530` | `0x801D5AD0` | 8-neighbor Large-unit adjacency validator |
| `func_000bcc28` / `func_000be820` | `game/accepted/library/src/lib/func_000bcc28.c`, `func_000be820.c` | `0x000BCC28`, `0x000BE820` | `0x801D01C8`, `0x801D1DC0` | Legion commander (`leadership == 2`) count & predicate |
| `army_resolve_squad_movement_type` | `game/accepted/library/src/lib/army_resolve_squad_movement_type.c` | `0x00040F88` | `0x8016B088` | 7-entry movement-type priority reducer (`D_80186FBC`) |
| `army_org_get_squad_movement_type` / `func_000bd26c` | `game/accepted/library/src/lib/army_org_get_squad_movement_type.c`, `func_000bd26c.c` | `0x000BD154`, `0x000BD26C` | `0x801D06F4`, `0x801D080C` | Army squad and Legion movement finalizers |
| `stage_squad_get_movement_type` / `func_0012D170` | `game/accepted/library/src/lib/stage_squad_get_movement_type.c`, `func_0012D170.c` | `0x00129068`, `0x0012D170` | `0x801D4928`, `0x801D8A30` | Scenario squad movement recompute & per-tick march updater |
| `movement/*.c` | `game/movement/policy.c`, `cycles.c`, `save-cache.c` | relocated | relocated | Editor movement-type speed/cost/priority & save-cache rebuild |
| `scenarios/capacity/*` | `game/scenarios/enemy-capacity.c`, `capacity/*.c` | relocated | relocated | 20-squad deployment expansion & expanded suspend/quick saves |

### Verification & Edge Cases
- **Shared `ESET` Physical Archives**: Multiple runtime scenario keys can map to the same physical `ESET` archive (`e.g.`, route variants); check `scenario-resources.md` and `uses` before editing shared rows.
- **Keep Deployed Character Records `< 100`**: Non-player character table `0x80195560` holds at most `100` 52-byte records across all enemy/neutral squads in a scenario (`sourceId <= 0x31`, `<= 20` Section 1 squads recommended).
