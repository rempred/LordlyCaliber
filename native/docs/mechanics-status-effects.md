[Game systems index](game-systems.md)

# Status effects

Technical reference for battle ailment flags, temporary Power/Poison attribute rebuilding, Petrification persistence, status immunities, weapon `statusOnHit`, Undead removal, and scripted key-character death hooks in *Ogre Battle 64* (US Rev 0).

## State Storage & Bitmasks

Battle actors and persistent character records store status flags in **different fields with different bit positions**:

| State / Ailment | Battle Actor `+0x40` (`u32`) | Action Effect / Status Code (`D3` / `D7`) | Weapon `B23` (`items.statusOnHit`) | Persistent Character `+0x33` (`u8`) | Survives Battle? |
|---|---|---|---|---|---|
| **Death** (`HP == 0`) | `0x01` (bit 0) | `16` (instant death) or lethal damage | — | `HP == 0` at `+0x18` (clears ailments) | Yes (`HP = 0`) |
| **Petrification** | `0x02` (bit 1) | `3` | `0x08` (`8`) | `0x04` (bit 2; Soldier companion `+0x00 & 0x04`) | **Yes** (`0x02 -> 0x04`) |
| **Sleep** | `0x04` (bit 2) | `4` | `0x02` (`2`) | Cleared on export | No |
| **Paralysis** | `0x08` (bit 3) | `8` | `0x04` (`4`) | Cleared on export | No |
| **Poison** | `0x10` (bit 4) | `10` | `0x20` (`32`, *editor adaptation*) | Cleared on export | No |
| **Power Up** | Actor `+0x44` (`f32` `+0.1` step) | `5` | `0x40` (`64`, *editor adaptation*) | Reset to `0.0f` on export | No |
| **Power Down** | Actor `+0x44` (`f32` `-0.1` step) | `6` | `0x80` (`128`, *editor adaptation*) | Reset to `0.0f` on export | No |
| **Undead Slaying** | Result event (`0x30`/`0x31`), no flag | `7` (`condition == 6` lethal) | `0x10` (lethal hit on class `0x2D..0x30`) | — | Removes undead for battle |
| **Remove Ailments** | Clears `+0x40 & ~0x3E` | `11` (combined Healing `88`/`90`) | — | Revive Stone / Altar clear `+0x33 & ~0x04` | — |

*Critical distinction*: Persistent character `+0x33` bit `0x02` is the **squad leader flag** (imported to battle actor `+0x40` bit `0x200`), **not** Petrification!

## Petrification

- **Combat Lockout**: Petrified actors (`actor +0x40 & 0x02`) cannot act, cannot evade (`battle_compute_hit_chance` returns `100%` hit), cannot participate in Combined Spells or Soldier Charge, do not count as living survivors in battle-outcome checks (`battle_set_result_phase`), and cannot receive post-battle Alignment convergence (`battle_actor_write_back_record`), XP (`func_002190AC`), or evolution (`battle_update_class_change_sequence`).
- **Persistence (`battle_actor_write_back_record` / `battle_roster_write_back_members`)**: Battle teardown translates actor `+0x40` bit `0x02` into persistent character `+0x33` bit `0x04` (and Soldier companion byte `0x80191074 + (id - 100)` bit `0x04`). On subsequent battles, `battle_roster_build_scene_actors` skips petrified members (`!(actor +0x40 & 0x02)` unless cutscene flag `+0x6084` is set). Training and scripted-preservation battles (`0x801976D8 & 0x08` or `0x80197B60 != 0`) restore pre-battle status.
- **Gaze of Terror Shield Rule (`D5 == 3` in `func_0022D14C`, z64 `0x0022DCEC..0x0022DD44`)**: Ignores evasion `H`; fails (`0%`) if any of the target's 4 equipment slots holds `equipType` `0x0E` (Light Shield) or `0x0F` (Heavy Shield), and auto-succeeds (`100%` primary hit before Petrification immunity `func_002379AC`) if unshielded.
- **Golem Transformation Exception (`battle_find_triggered_class_change`)**: A surviving Golem (`0x4E`) with baseline `STR >= 104` and `VIT >= 129` struck by a Petrification trigger (`type 0`) converts into Stone Golem (`0x4F`) instead of becoming petrified.
- **Cures**: In battle, combined Virtue Healing (`88` Healing, `90` Healing Plus; secondary effect `11`) clears `0x3E` including `0x02`. On the map/Army menu, **Revive Stone** (`6`), **Altar of Resurrection** (`7`), and Witch's Den cure persistent `+0x33 & 0x04`.

## Sleep and Paralysis

- **Turn Loss & Recovery (`func_0022EDD4` Sleep, `func_0022EC08` Paralysis)**: When a sleeping or paralyzed actor reaches its scheduled turn, Paralysis is tested before Sleep. Recovery rolls `(R % 100) <= actor->luck` (`+0x30` raw/rebuilt Luck, excluding item `B12`; nominal `min(Luck + 1, 100)%`, editable via `gameRules.sleepRecoveryChance` / `paralysisRecoveryChance`). Even when recovery succeeds, **that action is consumed**.
- **Physical Hit Wake-Up (`func_0022A964`)**: A nonlethal physical hit on a target with Sleep (`0x04`) and neither Petrification nor Paralysis (`(flags & 0x0E) == 0x04`) rolls `(R % 100) <= actor->luck` to wake the target *before* applying any weapon status from the hit.
- **Camp Ambush Sleep (`battle_roster_build_scene_actors`)**: Engaging a resting squad (`status[1] & 0x02`) inflicts Sleep (`0x04`) at battle start on every non-petrified member not immune to Sleep (`!func_0021062C(pri, sec, 4)`).
- **Earthquake Grounding**: Petrification, Paralysis, or Sleep allows ground-only Earthquake actions to hit `Sky` units that would otherwise be untargetable.

## Poison, Power Up, and Power Down (`battle_actor_apply_stat_modifier`)

Poison (`flag 0x10`, non-stacking `-0.1`) and Power Up / Power Down (`actor +0x44` `f32` accumulator, stacking `+0.1` / `-0.1` per application via `func_0021D784` / `func_0021D7A8`) rebuild `STR`, `VIT`, `INT`, `MEN`, `AGI`, `DEX` (`+0x24..+0x2E`) and `Luck` (`+0x30`) from the **persistent character baseline** (`0x80193BC0` or `0x80195560`), never compounding multiplicatively:

```c
/* Exact IEEE-754 order in accepted pure C: game/accepted/library/src/battle/battle_actor_apply_stat_modifier.c */
m = f32(actor->power_accum + step);          /* step = +0.1f, -0.1f, or 0.0f */
actor->power_accum = m;
effective = (actor->battle_flags & 0x10) ? (float)((double)m - 0.1) : m;

for each stat in [STR, VIT, INT, MEN, AGI, DEX, Luck]:
    rebuilt = clamp((s16)trunc_f32((float)base + (float)base * effective), 0, cap); /* cap 999, Luck 100 */
```

- **Remove Ailments (`effect == 11` in `func_0022B06C`)**: Clears `battle_flags & ~0x3E` and calls `func_0021D7CC` (`step = 0`), removing Poison's `-0.1` while **preserving** `power_accum` (`Power Up` / `Power Down` stacks remain!).
- **Evolution Interaction**: `battle_find_post_battle_class_change` compares current battle stats (`+0x24..+0x2E`) against evolution thresholds, so `Power Up` can push a unit over stat gates if it does **not** level up in that same battle. If the unit reaches `100` XP first, `battle_update_post_battle_rewards` calls `battle_actor_sync_from_player_record`, reloading clean persistent stats without reapplying `power_accum`.

## Coexistence & Application Matrix

| Source Path | Existing Flags Blocking Application | Flags Cleared on Application |
|---|---|---|
| **Direct primary status spell (`func_0022D14C`)** | Dead (`0x01`); no secondary ailment-mask block | ORs new bit directly (`Poison` also calls `func_0021D7CC`) |
| **Secondary status (`func_0022B06C`) — Petrify (`3`)** | Dead (`0x01`) or already Petrified (`0x02`) | Sets `0x02` |
| **Secondary status (`func_0022B06C`) — Paralysis (`8`)** | Dead, Petrified (`0x02`), or Paralyzed (`0x08`) (`flags & 0x0A`) | Sets `0x08` |
| **Secondary status (`func_0022B06C`) — Sleep (`4`)** | Dead, Petrified, Paralyzed, or Asleep (`flags & 0x0E`) | Sets `0x04` |
| **Secondary status (`func_0022B06C`) — Poison (`10`)** | Any of `0x02, 0x04, 0x08, 0x10` (`flags & 0x1E`) | Sets `0x10` + rebuilds stats |
| **Weapon hit (`func_0022A964`) — Petrify (`B23 & 0x08`)** | Already Petrified (`0x02`) | Clears `0x1C` (Sleep/Para/Poison), sets `0x02` |
| **Weapon hit (`func_0022A964`) — Paralysis (`B23 & 0x04`)** | `flags & 0x0A` | Clears `0x14` (Sleep/Poison), sets `0x08` |
| **Weapon hit (`func_0022A964`) — Sleep (`B23 & 0x02`)** | `flags & 0x0E` | Clears `0x10` (Poison), sets `0x04` |
| **Editor extended weapon hit (`game/items/weapon-hit.c`)** | `B23` `0x20` Poison / `0x40` Power Up / `0x80` Power Down | Delegates to `func_0022B06C` (`10` / `5` / `6`) + queues event `0x27`/`0x29`/`0x2A` |

*Note*: Retail weapon `func_0022A964` only checks `B23 & 0x0E` (Sleep/Paralysis/Petrification). Setting `items.statusOnHit` to `32` (Poison), `64` (Power Up), or `128` (Power Down) in the CLI automatically installs the `game/items/weapon-hit.c` adaptation!

## Immunities, Undead, and Scripted Key Deaths

- **Immunity Filter (`func_00237890` weapon B23 mask, `func_002379AC` action status code, `battle_class_has_status_immunity` class immunity)**: Combines class immunity byte (per-class status table) and all 4 equipped items' `B24` immunity bits (`0x02` Sleep, `0x04` Paralysis, `0x08` Petrification, `0x20` Poison; e.g., Smooth Stone, Awaken Stone, Stability Stone, Peridot, Talisman, Clau Solace).
- **Undead (`0x2D` Zombie M, `0x2E` Zombie F, `0x2F` Skeleton, `0x30` Ghost)**: Ordinary `HP == 0` knocks them down temporarily in battle (`scenario_end_revive_undead_units` also restores undead HP to max after scenario clear). Lethal damage from an action with `status == 7` (`condition == 6`, e.g., Virtue spells / Banish) or a weapon with `B23 & 0x10` (`battle_actor_schedule_defeat` -> `battle_actor_secondary_class_is_45_to_48`) triggers holy removal (`events 0x30/0x31`).
- **Scripted Key-Character Death (`func_00239AA4`)**: Before `battle_actor_schedule_defeat` applies holy/ordinary death, `func_002224F4` runs scheduler slot 4 (`opcode 0x10` in the scenario's event row) and stores scheduler flags at `g_battle_scene_context + 0x606A`; if matching side/leader conditions hold and `0x8000` is clear, combat terminates for the scripted death scene.

## Modder reference

### Structured CLI & Editor Operations
- **Weapon status on hit (including Poison & Power Up/Down)**: `{"op": "set", "table": "items", "ids": [11], "values": {"statusOnHit": 32}}` (`0` None, `2` Sleep, `4` Paralysis, `8` Petrification, `32` Poison, `64` Power Up, `128` Power Down; installs `game/items/weapon-hit.c` when `>= 32`). Use `b23Raw` bit `0x10` for lethal undead slaying and `b24Raw` bits `0x02|0x04|0x08|0x20` for gear status immunity.
- **Spell / attack primary & secondary status**: `{"op": "attack.set", "id": 75, "effect": 10, "status": 0, "condition": 2, "chance": 100}` (`effect` / `status` choices: `3` Petrification, `4` Sleep, `5` Power Up, `6` Power Down, `7` Undead slaying, `8` Paralysis, `10` Poison, `11` Remove ailments, `16` Death).
- **Global status strength & recovery rates**: `{"op": "rules.set", "gameRules": {"poisonStrength": 10, "powerUpStrength": 10, "powerDownStrength": 10, "sleepRecoveryChance": -1, "paralysisRecoveryChance": -1}}` (`-1` = retail `min(Luck + 1, 100)%`; `0..100` = fixed percentage).

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Battle RAM | Role |
|---|---|---:|---:|---|
| `func_0022B06C` | `game/accepted/library/src/battle/func_0022B06C.c` | `0x0022B06C` | `0x801E7D9C` | Secondary status dispatcher (`codes 3..11`: eligibility, flag writes, cure) |
| `battle_actor_apply_stat_modifier` | `game/accepted/library/src/battle/battle_actor_apply_stat_modifier.c` | `0x0021D450` | `0x801DA180` | Temporary attribute rebuild for `power_accum` (`+0x44`) and Poison (`0x10`) |
| `func_0022A964` | `game/accepted/library/src/battle/func_0022A964.c` | `0x0022A964` | `0x801E7694` | Physical nonlethal hit: Sleep wake-up roll + weapon `B23` ailment application |
| `battle_actor_schedule_defeat` | `game/accepted/library/src/battle/battle_actor_schedule_defeat.c` | `0x0022A280` | `0x801E6fb0` | Lethal hit handler: Death (`0x01`), key-death check, weapon `B23 & 0x10` undead removal |
| `func_0022D14C` | `game/accepted/library/src/battle/func_0022D14C.c` | `0x0022D14C` | `0x801E9E7C` | Magic/special status executor, secondary rolls, Gaze shield override |
| `func_0022EDD4` | `game/accepted/library/src/battle/func_0022EDD4.c` | `0x0022EDD4` | `0x801EBB04` | Turn-start Sleep recovery check |
| `func_0022EC08` | `game/accepted/library/src/battle/func_0022EC08.c` | `0x0022EC08` | `0x801EB938` | Turn-start Paralysis recovery check |
| `func_00237890` / `func_002379AC` | `game/accepted/library/src/lib/func_00237890.c`, `func_002379AC.c` | `0x00237890`, `0x002379AC` | `0x801F45C0`, `0x801F46DC` | Combined class + 4-slot equipment `B24` status-immunity filters |
| `battle_actor_write_back_record` | `game/accepted/library/src/battle/battle_actor_write_back_record.c` | `0x0021C140` | `0x801D8E70` | Battle-to-persistent export (clears temporary ailments, maps `0x02 -> +0x33 & 0x04`) |
| `weapon-hit.c` | `game/items/weapon-hit.c` | `0x0022A964` | `0x801E7694` | Editor adaptation adding `B23` `0x20`/`0x40`/`0x80` weapon Poison / Power Up / Power Down |

### Verification & Edge Cases
- **Ji'ylga's Bow Golem Check Uses Exact `B23 == 8`**: Physical Golem->Stone Golem conversion in `func_0022BFF8`/`func_0022C78C` checks `B23 == 8` (equality, not `B23 & 8`), so combining Petrification (`0x08`) with Dragon-slaying (`0x01`) or Undead-slaying (`0x10`) on a weapon disables its Golem conversion trigger unless the executor is also patched.
- **Weapon Clearing Poison Does Not Immediately Rebuild Stats**: When retail weapon Sleep/Paralysis/Petrification clears `0x10` (Poison) via bitmask `& ~0x1C` / `& ~0x14` / `& ~0x10` in `func_0022A964`, it does not call `func_0021D7CC`, so reduced stats persist until the next Power/cure rebuild or battle end.
