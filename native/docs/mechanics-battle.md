[Game systems index](game-systems.md)

# Battle turns, rows, and tactics

Technical reference for combat actor construction, 3×3 row action selection, turn scheduling, tactics, battle command gauge (AP), victory/tiebreak resolution, and action-stream capacity in *Ogre Battle 64* (US Rev 0).

## Combat Modes & Actor Construction (`battle_roster_build_scene_actors`)

- **In-Scenario Combat**: Bounded clash; each living actor executes up to its `action_limit` (`+0x70`), after which combat enters result settlement (`phase 9 -> 5 -> 8 -> 7 -> 12`).
- **Training Combat (`0x801976D8 & 0x08`)**: Cycles rounds indefinitely until one side has zero living, non-petrified survivors; suppresses Soldier graduation, evolution, attack class-conversions, death persistence, and caps the command gauge at `2` segments.
- **Battle Actor Pool**: 20 slots of `0xF8` (`248`) bytes at `g_battle_scene_context + 0x1C4 + i * 0xF8`. Unit IDs `< 30` import from persistent player records (`0x80193BC0`, stride `0x38`); unit IDs `>= 30` import from scenario records (`0x80195560`, stride `0x34`). Soldier group IDs `100..219` copy template stats from record `0`, zero Fatigue (`+0x3E = 0`), and load group HP from `0x80190F80` (`0x801953F0` for enemy Soldiers).
- **Princess `+1` Action Bonus (`FIND_PEER` in `battle_roster_build_scene_actors.c`)**: If a side's squad leader (`battle_flags & 0x200`) has `secondary_class == 0x21` (Princess) and is alive and unpetrified, **every other member** (`actor != peer`) on that side receives `action_limit = rowActionCount + 1`. The Princess herself does not receive `+1`.

## Rows, Actions, and Action Counts (`class B43..B48`)

Saved grid tokens `0..8` map to `column = token % 3` and `row = token / 3` (`remap_token` rotates formation facing based on map approach angle in `0x801976EC` / `0x801976E0`; boss classes `0x87`, `0x88`, `0xA1` lock their raw grid cells). `battle_formation_row_to_rank` normalizes actor formation row to class row index `0` (Front), `1` (Middle), or `2` (Rear):

| Row Selector | Class Action Byte (`CLI field`) | Class Count Byte (`CLI field`) | Typical Targeting Behavior |
|---:|---|---|---|
| `0` (Front) | `statOff + B43` (`attack0`) | `statOff + B44` (`attackCount0`) | Melee strikes hit closest occupied enemy row (`Front -> Middle -> Rear`) unless ranged/spell |
| `1` (Middle) | `statOff + B45` (`attack1`) | `statOff + B46` (`attackCount1`) | Hybrid / support / ranged |
| `2` (Rear) | `statOff + B47` (`attack2`) | `statOff + B48` (`attackCount2`) | Ranged, row/all-target spells, healing |

`class_get_row_attack_id` (action ID) and `class_get_row_attack_count` (action count) select between `primary_class` and `secondary_class` via the `B57` class-copy rule (`primary` iff `class[primary].B57 == secondary`, else `secondary`).

## Turn Scheduling & Group Dispatch (`battle_build_command_stream` / `battle_build_row_action_order`)

1. **Bucket Grouping (`battle_build_row_action_order`)**: Groups actors by formation line (`position < 6 ? position : position - 3`, pairing `3/6`, `4/7`, `5/8` up to 3 actors per bucket) and sorts candidates by `AGI` (`+0x2C`).
2. **Pass Advancement**: Within each pass (`g_battle_command_stream->field00`), actors with `actions_used < action_limit` act in descending effective `AGI` order (including equipment `AGI` and temporary Power/Poison rebuilds).
3. **Group Resolvers Before Solo Action (`battle_build_command_stream`)**:
   - First tries physical Soldier multi-group Charge (`func_00230A9C`).
   - If that returns `0`, tries Combined Spell synthesis (`func_0022F580`).
   - Otherwise dispatches single-actor action (`battle_actor_resolve_turn` -> `func_0022EF50` -> `func_0022B1F4` / `func_0022BFF8` / `func_0022C78C` / `func_0022D14C`).

## Battle Tactics (`func_00233D0C`)

Runtime tactic (`saved squad +0x17` / `active +0x1E` / battle context `g_battle_scene_context + 0x1C0`) uses **0-based** IDs (`0..3`), whereas ESET Section 1 byte `8` stores **1-based** IDs (`1..4`):

| Runtime ID (`ESET byte 8`) | Tactic Name | Target Selection in `func_00233D0C` | Side Effects |
|---:|---|---|---|
| `0` (`1`) | **Autonomous** | Uniform random `rows[rand() % count]` among valid targets | Kill Alignment term `-1` (`tacticAuto`); allows Charge & Combined Spells |
| `1` (`2`) | **Attack Strongest** | Highest current `HP` (`rows[i]->hp`) | Kill Alignment term `0` (`tacticStrong`); **disables Soldier Charge & Combined Spells** (`func_0020D814 == 1`) |
| `2` (`3`) | **Attack Leader** | First target with leader `flag 9` (`0x200`), else random | Kill Alignment term `+1` (`tacticLeader`); converges casters on leader for Combined Spells |
| `3` (`4`) | **Attack Weakest** | Highest deterministic expected damage `battle_resolve_single_attack_amount(source, rows[i], 0, 0, 0)` | Kill Alignment term `0` (`tacticWeak`); allows Charge & Combined Spells |

## Battle Command Gauge / Action Points (`func_0021AE6C` & `func_00215CF0`)

Relative to `g_battle_scene_context`, `+0x1AC` (`f32`) stores partial charge points and `+0x1B0` (`u32`) stores completed bar segments (`0..3`). **1 bar segment = `260.0` charge points.**

- **Initialization (`battle_set_result_phase`)**: Starts at `0` segments and **`259.0` partial points** (so segment 1 unlocks on the very first charge tick). Carrying **Charge Horn** (`consumable 0x1F` / `31`) starts at **`3` segments** and `259.0` partial points.
- **Time Charge per Tick (`func_0021B0A0` -> `func_0021AE6C`)**:
  - `T = 1.0` when battle animations are ON (`0x800E9C12 == 1`), `T = 1.6` when animations are OFF (`0x800E9C12 == 0`), `0.0` when paused (`0x801CE8C4 == 0`).
  - `0` segments stored: `+ T * 260 / 30` per tick (~1s at 30 Hz).
  - `1` segment stored: `+ T * 260 / 600` per tick (~20s at 30 Hz).
  - `2` segments stored: `+ T * 260 / 1200` per tick (~40s at 30 Hz; capped at `2` segments + `260.0` partial in Training/special battles).
  - `3` segments stored: `+ 0`.
- **Damage Received Charge (`func_0021EBBC` -> `func_0021AE6C`)**: Player-side actual HP lost adds `hpLost * 260 / 150` charge points (`150` player HP lost = `+1` full bar segment; capped at target's remaining HP). Damage dealt to enemies adds `0`.
- **Command Costs (`func_00215CF0`)**:
  - Change Tactic: **`1` segment** (`0` if selecting the already-active tactic); retains partial charge.
  - `Talk` (wild-monster encounter `func_0020BF6C != 0`): **`1` segment**; enters phase `6` (`battle_update_persuasion_sequence`).
  - `Retreat`: **`2` segments**; writes explicit loss override (`+0x6087 = 1`).
  - `Elem Pedra`: **`3` segments**; executes `func_00232458` and zeroes both stored segments and partial charge.

## Battle Outcome & Victory Rules (`battle_set_result_phase` / `battle_is_special_encounter`)

Playback accumulates actual HP lost (excluding overkill) into `g_battle_scene_context + 0x6060` (player HP lost) and `+0x6064` (opponent HP lost). Final result `+0x6068` (`0` = player win, `1` = player loss, `2` = draw):

1. **Special Boss Rule (`battle_is_special_encounter`)**: For boss Danika (`0x87`), ESET boss slot `0x1E`, scenario key `0x3B` slots `0x1E..0x22`, or slot `0x1F` on keys `0x27, 0x2D..0x2F, 0x34, 0x3C`, if the opponent leader is alive and unpetrified at battle end, preliminary result is **`1` (player loss)** regardless of damage totals!
2. **Ordinary Outcome Order**:
   - Neither side has a living, unpetrified survivor -> `2` (draw).
   - Only player has a survivor -> `0` (win); only opponent -> `1` (loss).
   - **Immobile (`moveType == 7`) Tiebreak**: If both survive and exactly one squad has derived movement type `7` (`squad +0x18 == 7`, e.g., daytime Vampire coffin or stronghold garrison), the `Immobile` side wins (`0` or `1`); if both are `7`, `2` (draw).
   - **Damage Received Comparison**: Player lost less HP (`+0x6060 < +0x6064`) -> `0` (win); player lost more HP -> `1` (loss); equal -> `2` (draw).
3. **Explicit Overrides**: `resultFlags & 0x0400` forces `1`; then explicit byte `+0x6087 == 1` (Retreat) forces `1`, while `+0x6087 in {2, 3}` (Talk/scripted) forces `0`.

## High-Attack Action-Stream Overflow & `highAttackStreamSplit`

In retail in-scenario combat, the action-stream buffer at `g_battle_command_stream` (`0x801A72A0`) stores its control/length words at `context + 0x810..0x819`. High total attack counts (`> ~28` actions per round across both squads) overflow `0x800` bytes during backward insertion (`0x801CD01C`), corrupting `context + 0x814` and crashing or stalling combat. Enabling `{"op": "rules.set", "highAttackStreamSplit": true}` relocates the enlarged packet stream to Expansion/free RAM (`0x80450000`) and splits the trailer (`game/attacks/battle-state.h`).

## Modder reference

### Structured CLI & Editor Operations
- **Class row actions & attack counts**: `{"op": "set", "table": "classes", "ids": [2], "values": {"attack0": 1, "attackCount0": 2, "attack1": 1, "attackCount1": 1, "attack2": 1, "attackCount2": 1}}`.
- **Attack targeting & multi-strike properties**: `{"op": "attack.set", "id": 55, "strikeCount": 6, "targetSide": 0, "targetPattern": 0, "targetMask": 0, "playback": 0}`.
- **High-attack buffer relocation**: `{"op": "rules.set", "highAttackStreamSplit": true}` (required when authoring high `attackCount0..2` values).
- **Enemy squad tactic**: `{"op": "scenario.set", "key": 1, "squad": {"row": 0, ...}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Battle RAM | Role |
|---|---|---:|---:|---|
| `battle_roster_build_scene_actors` | `game/accepted/library/src/lib/battle_roster_build_scene_actors.c` | `0x0020DB10` | `0x801CA680` | Builds 20 actors, Princess `+1` action, Centurion Soldier `latch`, camp Sleep |
| `battle_build_row_action_order` | `game/accepted/library/src/battle/battle_build_row_action_order.c` | `0x00231CC0` | `0x801EE9F0` | 3-actor column bucketing and `AGI` turn sorting |
| `battle_build_command_stream` | `game/accepted/library/src/battle/battle_build_command_stream.c` | `0x00232D7C` | `0x801EFAAC` | Top-level action scheduler (Charge -> Combined Spell -> solo action) |
| `func_00233D0C` | `game/accepted/library/src/lib/func_00233D0C.c` | `0x00233D0C` | `0x801F0A3C` | Target selection for tactics `0..3` |
| `func_00215CF0` | `game/accepted/library/src/battle/func_00215CF0.c` | `0x00215CF0` | `0x801D2A20` | Interrupt command menu (Tactic, Talk, Retreat, Elem Pedra AP spending) |
| `func_0021B0A0` | `game/accepted/library/src/battle/func_0021B0A0.c` | `0x0021B0A0` | `0x801D7DD0` | Per-tick gauge caller (`T = 1.0` anim on, `1.6` anim off) |
| `func_0021AE6C` | *(ASM only)* | `0x0021AE6C` | `0x801D7B9C` | Command gauge accumulator (`260` pts/bar, `/30`, `/600`, `/1200`, `hp*260/150`) |
| `battle_set_result_phase` | *(ASM only)* | `0x002152FC` | `0x801D202C` | Gauge init (`259.0`, Charge Horn `0x1F`), battle result `+0x6068`, Unity `+5`, Soldier progress |
| `battle_is_special_encounter` | *(ASM only)* | `0x00213B50` | `0x801D0880` | Boss-leader survival override on battle outcome |
| `func_0021EBBC` | `game/accepted/library/src/battle/func_0021EBBC.c` | `0x0021EBBC` | `0x801DB8EC` | Action-stream playback, HP loss accounting, terminal `0x41` dispatch |
| `battle-state.h` / `high-attack-*.s` | `game/attacks/battle-state.h`, `game/tools/high-attack-*.s` | `0x034F00` / `0x027A0000` | `0x80440000` | Enlarged action-stream split for high attack counts |

### Verification & Edge Cases
- **Unit Info `x9` Display Wrap**: Setting `attackCount0..2` to `9` wraps the Unit Info card display to `x1`, even though combat executes all `9` attacks. Always verify high attack counts in actual in-scenario combat (not Training, which masks stream-length crashes by resetting rounds).
- **Boss Slot `0x1E` Outcome Rule**: Moving a non-boss squad into ESET `sourceId == 0x1E` triggers `battle_is_special_encounter`, causing the player to lose every clash where that squad's leader survives!
