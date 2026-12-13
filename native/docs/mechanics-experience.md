[Game systems index](game-systems.md)

# Experience and levelling

Technical reference for battle XP calculation (`func_002190AC`), Size weights (`0.8` / `1.0` / `1.5`), Manual of Warfare ordering, the `100`-XP level-up reset (`battle_update_post_battle_rewards`), and editor XP scaling/reserve/training rules in *Ogre Battle 64* (US Rev 0).

## Storage & Level-Up Lifecycle

```text
Persistent character +0x35 (u8, 0..99)
  --[battle import]--> Battle actor +0x32 (u8)
  --[phase 5 award]--> +0x32 += award (0..100)
  --[if +0x32 >= 100]-> +0x32 = 0 (NO carryover!), character_apply_level_up(), func_0021C074() reload
  --[teardown]-------> Persistent character +0x35 (via battle_actor_write_back_record / battle_roster_write_back_members)
```

- **Hard `0` Reset at `100` (`battle_update_post_battle_rewards`)**: When `actor->experience (+0x32) >= 100`, the handler writes **`0`** (it does **not** subtract `100`—any overflow XP is discarded!) and calls `character_apply_level_up` once.
- **Maximum 1 Level Per Battle**: Because `battle_update_post_battle_rewards` visits each actor slot once and caps `award <= 100`, a character can gain at most **1 level** per battle.
- **Who Receives `0` XP**: Opponents (`side != 0` or `playerSquad >= 30`), dead (`flag 0x01`) or petrified (`flag 0x02`) actors, Soldiers (`secondary_class == 1`—Soldier template level `0x80193BD3` is set per scenario from `ESET` `baseLevel`), temporary `flag 0x1000` companions, and characters already at `level >= 99`.

## Exact Battle XP Formula (`func_002190AC`)

For each eligible player recipient (`level < 99`) and non-zero `shareDivisorCount` (number of qualifying allied recipients sharing XP):

### 1. Defeated Reward Sources (`sourceCount`)
Collects two lists of defeated opponents:
- Queued defeated levels recorded earlier in combat state (each assigned default `sizeWeight = 1.0`).
- Scanned opponent battle actors (`slots 0..19`) with `currentHP == 0`, using `sourceLevel = enemy.+0x31` and `sizeWeight` resolved from the enemy's class pair (`+0x4B`, `+0x4F`) via `class_get_unit_size`:

| Defeated Class `unitSize` (`nameOff+4`) | Formation Category | `sizeWeight` (`f64` at `0x002299A0`) | Retail Classes |
|---:|---|---:|---|
| `0` | Regular | **`0.8`** | Soldier (`0x01`) only |
| `1` | Regular | **`1.0`** | All 137 regular human/demihuman/undead classes |
| `2` | Large | **`1.5`** | All 26 Large beasts, dragons, and golems |

*(Note: `unitSize` is read on the **defeated enemy**, never the XP recipient! Distinguish `unitSize = 0` (`0.8×`) from `unitSize = 1` (`1.0×`) even though both occupy 1 regular grid cell.)*

### 2. Floating-Point Accumulation, Manual of Warfare, and Baseline XP
```text
levelTerm_i  = max(sourceLevel_i - recipientLevel + 8, 1)                 # integer
sourceTerm_i = f32(f64(f32(levelTerm_i * levelTerm_i) / f32(shareDivisorCount)) * sizeWeight_i)
rawXP        = sum_i(sourceTerm_i)                                        # f32 sum

manualMult   = 2 if squadCarriesItem(29) else 1                           # 29 = Manual of Warfare (func_0020F9AC)
coreXP       = 0 if sourceCount == 0 else clamp(ceil_f32(rawXP * manualMult), 1, 100)

baselineOn   = ((u8[0x801976D8] & 0x08) == 0) && (u16[0x80197B60] == 0)   # disabled in Training & preservation!
baselineXP   = manualMult if baselineOn else 0                            # +1 (+2 with Manual) participation XP

award        = 0 if (coreXP + baselineXP) == 0 else clamp(coreXP + baselineXP, 1, 100)
```

- **Equal-Level Benchmark**: At `sourceLevel == recipientLevel`, `levelTerm = 8`, so `8^2 = 64` XP before dividing by `shareDivisorCount` (`1` solo unit killing `1` equal-level enemy gets `64 + 1 = 65` XP; `5` regular members sharing `1` kill get `ceil(64 / 5) + 1 = 14` XP).
- **Training Mode (`0x801976D8 & 0x08`)**: `baselineOn` is `false` (`baselineXP = 0`), so killing `0` enemies in Training awards `0` XP (whereas in-scenario clashes award `1` or `2` participation XP even with `0` kills). Editor `gameRules.trainingBonus` adds flat post-win Training XP (doubled by Manual of Warfare, capped at `100`).

## Modder reference

### Structured CLI & Editor Operations
- **Global XP multiplier, Reserve XP, and Training XP bonus**:
  - `{"op": "rules"}`
  - `{"op": "rules.set", "experienceScalePercent": 150, "gameRules": {"reserveXp": 25, "trainingBonus": 15}}`
    - `experienceScalePercent`: Scales battle XP awards (`game/tools/experience.c`).
    - `reserveXp` (`0..100`, retail `0`): Awards flat XP at normal mission completion to unassigned reserve characters; reaching `100` resets XP to `0` and applies `1` level via normal class/gear growth (`game/tools/reserve-xp.s`; requires 8 MiB Expansion Pak).
    - `trainingBonus` (`0..100`, retail `0`): Extra XP per eligible survivor on a Training win (doubled by Manual of Warfare, total capped at `100`).
- **Enemy XP yield category (`unitSize` `0`=`0.8×`, `1`=`1.0×`, `2`=`1.5×`)**:
  - `{"op": "set", "table": "classes", "ids": [1], "values": {"unitSize": 0}}` *(Warning: `unitSize: 2` also changes grid footprint to Large 2-slot!).*
- **World-map Training rosters & fees**:
  - `{"op": "training", "node": 2}` and `{"op": "training.set", "row": 0, "price": 15, "members": [...]}` (`fee = price * highestSquadMemberLevel * 2` at runtime; constructed by `game/tools/training-constructor.c`).

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `func_002190AC` | *(ASM only)* | `0x002190AC` | `0x801D5DDC` | Battle XP award calculator (`levelTerm^2 / share`, Size `0.8/1.0/1.5`, Manual, `ceil_f32`) |
| `battle_update_post_battle_rewards` | *(ASM only)* | `0x00219470` | `0x801D61A0` | Phase-5 XP adder, `>= 100` zero-reset, `character_apply_level_up` & `battle_actor_sync_from_player_record` caller |
| `class_get_unit_size` | `game/accepted/library/src/lib/class_get_unit_size.c` | `0x00043D1C` | `0x8016DE1C` | Resolves defeated enemy `unitSize` (`0`, `1`, `2`) |
| `func_0020F9AC` | `game/accepted/library/src/overlays/descriptor_10/func_0020F9AC.c` | `0x0020F9AC` | `0x801CC51C` | Scans squad's 10 carried-item bytes (`+0x0D..+0x16`) for Manual of Warfare (`29`) |
| `character_apply_level_up` | `game/accepted/library/src/lib/character_apply_level_up.c` | `0x00044AA4` | `0x8016EBA4` | Increments level and applies permanent stat/equipment growth |
| `battle_actor_write_back_record` / `battle_roster_write_back_members` | `game/accepted/library/src/battle/battle_actor_write_back_record.c`, `battle_roster_write_back_members.c` | `0x0021C140`, `0x0021C3B0` | `0x801D8E70`, `0x801D90E0` | Writes battle XP (`+0x32`) and stats back to persistent `+0x35` |
| `experience.c` / `reserve-xp.s` / `training-constructor.c` | `game/tools/experience.c`, `reserve-xp.s`, `training-constructor.c` | relocated | relocated | Editor XP scaling, mission-end Reserve XP, and Training opponent builder |

### Verification & Edge Cases
- **Champion Statuette (`consumable 9`)**: Sets `+0x35 = 0` and calls `character_apply_level_up` directly (`func_00041098`), discarding any partial XP progress toward the next level.
- **Level-Up Does Not Heal Current HP**: `character_apply_level_up` increases `max_hp` (`+0x16`) without adding to `hp` (`+0x18`), whereas new-character initialization (`character_init_stats_to_level`) sets `hp = max_hp`.
