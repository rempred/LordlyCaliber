[Game systems index](game-systems.md)

# Attribute growth

Technical reference for per-level attribute gains (`character_apply_level_up`), packed equipment growth lanes (`item B20..B21`), new-character back-simulated initialization (`character_init_stats_to_level`), and level-history fields (`class B53..B57`) in *Ogre Battle 64* (US Rev 0).

## One-Level Growth Formula (`character_apply_level_up`)

Accepted pure-C `character_apply_level_up` (`game/accepted/library/src/lib/character_apply_level_up.c`, z64 `0x00044AA4`, Resident RAM `0x8016EBA4`):

1. **Level Guard & Increment**: Reads `character->level` (`+0x13`). If `level >= 99`, returns immediately. Otherwise increments `level` by `1`.
2. **Growth Class Source**: Reads **`secondary_class` (`+0x12`)** directly for all 7 class growth bytes (`primary_class` `+0x11` is **not** used for growth rates, only when resolving default `0x0000` equipment slots!).
3. **Stat Gain Calculation**:
   - **Ordinary classes (`secondary_class != 1`)**: Makes **2** calls to 15-bit LCG `rand()` (`func_0002CBCC`: `state = state * 0x4E6D + 0x3039; return (state >> 16) & 0x7FFF`) per stat (`14` RNG calls total across the 7 stats):
     ```text
     gain(stat) = classGrowthByte(secondary_class, stat) + (rand() % 2) + (rand() % 2) + equipGrowthSum(stat)
     ```
     Each stat gains `base + {0, 1, 2}` (`25%` `+0`, `50%` `+1`, `25%` `+2`; mean **`base + 1`**) plus equipment growth.
   - **Soldier (`secondary_class == 1`)**: Makes **`0` RNG calls** and adds deterministic `+1`:
     ```text
     gain(stat) = classGrowthByte(1, stat) + 1 + equipGrowthSum(stat)
     ```
   - **Luck (`+0x28`)**: Has **no** class growth byte and **no** RNG roll:
     ```text
     gain(Lck) = equipGrowthSum(Lck)          # clamped to [0, 100]
     ```
4. **Caps & Untouched Fields**: `maxHP` (`+0x16`) and `STR..DEX` (`+0x1C..+0x26`) clamp to **`999`**; `Luck` (`+0x28`) clamps to **`0..100`**. **`currentHP` (`+0x18`) and `Alignment` (`+0x1B`) are unchanged.**

## Class Base & Growth Byte Layout (`72`-Byte Record)

With `nameOff = 0x0005DAD8 + classId * 72 + 60` (RAM `0x80187C14 + classId * 72`) and `statOff = nameOff + 12` (RAM `0x80187C20 + classId * 72`):

| Attribute | Base Field (`u16BE` / `u8`) | CLI Base Field | Growth Byte (`u8` unsigned!) | CLI Growth Field | Retail Growth Range |
|---|---|---|---|---|---|
| **Max HP** | `nameOff + 8..9` (`u16BE`) | `baseHp` | `nameOff + 10` (`statOff - 2`) | `hpGrowth` | `2..7` |
| **STR** | `statOff + B0..B1` (`u16BE`) | `strBase` | `statOff + B2` | `strGrowth` | `1..6` |
| **VIT** | `statOff + B4..B5` (`u16BE`) | `vitBase` | `statOff + B6` | `vitGrowth` | `1..6` |
| **INT** | `statOff + B8..B9` (`u16BE`) | `intBase` | `statOff + B10` | `intGrowth` | `1..6` |
| **MEN** | `statOff + B12..B13` (`u16BE`) | `menBase` | `statOff + B14` | `menGrowth` | `2..5` |
| **AGI** | `statOff + B16..B17` (`u16BE`) | `agiBase` | `statOff + B18` | `agiGrowth` | `1..5` |
| **DEX** | `statOff + B20..B21` (`u16BE`) | `dexBase` | `statOff + B22` | `dexGrowth` | `1..6` |
| **LCK** | `statOff + B23` (`u8`) | `luck` | *(none)* | — | — |

**Warning (`0xFF == 255`)**: Growth bytes are read as **unsigned `u8`**. Twelve non-combatant/special NPC classes (`0x4D` Giant, `0x64` Prognar, `0x7D..0x86` Hugo/Frederick/Commoners/normal Danika) store `0xFF` in all 7 growth bytes, which literally adds **`+255` per level**, not `0`!

## Packed Equipment Growth Lanes (`item B20..B21`)

Resolved across all 4 character slots (`+0x2A..+0x30`, falling back to class defaults `B34..B40` when override `== 0x0000`). Each byte holds four 2-bit unsigned lanes (`0..3`) read by pure-C getters `equipment_get_hp_growth_bonus`..`equipment_get_luck_growth_bonus`:

| Byte & Bits | Getter Symbol | CLI `items` Field | Permanent Gain Added Per Level While Equipped | Retail Nonzero Items (all value `1`) |
|---|---|---|---|---|
| `B20` bits `7:6` | `equipment_get_hp_growth_bonus` | `growthHpStr` | Adds to **BOTH `Max HP` AND `STR`** (called twice!) | 5 items (e.g., Sword of Tiamat, Mastaba's Barrier gear) |
| `B20` bits `5:4` | `func_00045800` | `growthUnknown` | **Unused** (`character_apply_level_up` never calls `func_00045800`!) | 6 items (Ogre set `0x26/0x3F/0x97/0xB8/0xE3`, Firecrest `0xFF` — **no effect in retail!**) |
| `B20` bits `3:2` | `equipment_get_intelligence_growth_bonus` | `growthInt` | Adds to **`INT`** | 9 items |
| `B20` bits `1:0` | `equipment_get_agility_growth_bonus` | `growthAgi` | Adds to **`AGI`** | 5 items |
| `B21` bits `7:6` | `equipment_get_dexterity_growth_bonus` | `growthDex` | Adds to **`DEX`** | 5 items |
| `B21` bits `5:4` | `equipment_get_vitality_growth_bonus` | `growthVit` | Adds to **`VIT`** | 5 items |
| `B21` bits `3:2` | `equipment_get_mentality_growth_bonus` | `growthMen` | Adds to **`MEN`** | 6 items |
| `B21` bits `1:0` | `equipment_get_luck_growth_bonus` | `growthLck` | Adds to **`LCK`** on natural level-ups *(overwritten during `character_init_stats_to_level` init!)* | 0 retail items |

## Generated Character Initialization & Level History (`character_init_stats_to_level` & `B53..B57`)

When the game constructs an enemy, wild monster, Soldier graduate, or story recruit at target `level = L` (`character_init_stats_to_level`, z64 `0x0004501C`, RAM `0x8016F11C`):

1. **Level-1 Base**: Resolves the level-1 history class via `class_resolve_history_at_level` (`class B53..B57`) and copies its `baseHp` and `strBase..dexBase`.
2. **Simulated Level Loop (`2..L`)**: For each intermediate level `k`, resolves the history class for `k`:
   - Let `C = (class[primary].B57 == secondary) ? primary : secondary`.
   - If `class[C].B54 != 0xFF && k < class[C].B54` -> `class[C].B53` (`baseClass`, `baseTransitionLevel`).
   - Else if `class[C].B56 != 0xFF && k < class[C].B56` -> `class[C].B55` (`intermediateClass`, `finalTransitionLevel`).
   - Else -> `C` *(e.g., Paladin `0x13` grows as Fighter `1..5`, Knight `6..14`, Paladin `15+`)*.
   - Temporarily sets both character class bytes to that history class and calls `character_apply_level_up`!
3. **Post-Loop Finalization**: Restores original `(primary, secondary)` class bytes, sets **`currentHP = maxHP`**, sets `Alignment` from `B31`, sets `Element` from `B58`, and **overwrites `Luck` (`+0x28`) with `class.B23`** (wiping any simulated `growthLck` from levels `2..L`!).

## Modder reference

### Structured CLI & Editor Operations
- **Class base stats, growth rates, and level-history classes/cutoffs**:
  - `{"op": "records", "table": "classes", "ids": [19], "fields": ["baseHp", "hpGrowth", "strBase", "strGrowth", "baseClass", "baseTransitionLevel", "intermediateClass", "finalTransitionLevel", "classCopyMatch"]}`
  - `{"op": "set", "table": "classes", "ids": [19], "values": {"strGrowth": 5, "vitGrowth": 4, "baseClass": 2, "baseTransitionLevel": 6, "intermediateClass": 5, "finalTransitionLevel": 15}}` (`255` = `0xFF` disables a transition cutoff).
- **Item permanent per-level growth bonuses (`0..3` per lane)**:
  - `{"op": "set", "table": "items", "ids": [255], "values": {"growthHpStr": 1, "growthInt": 1, "growthVit": 1, "growthMen": 1, "growthAgi": 1, "growthDex": 1, "growthLck": 1}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Resident RAM | Role |
|---|---|---:|---:|---|
| `character_apply_level_up` | `game/accepted/library/src/lib/character_apply_level_up.c` | `0x00044AA4` | `0x8016EBA4` | Single-level stat & item-lane growth writer |
| `character_init_stats_to_level` | `game/accepted/library/src/lib/character_init_stats_to_level.c` | `0x0004501C` | `0x8016F11C` | Level `1..L` character initializer using `B53..B57` history |
| `class_resolve_history_at_level` | `game/accepted/library/src/lib/class_resolve_history_at_level.c` | `0x00044934` | `0x8016EA34` | Standalone `B53..B57` level-history class resolver |
| `equipment_get_hp_growth_bonus`..`equipment_get_luck_growth_bonus` | `game/accepted/library/src/lib/equipment_get_hp_growth_bonus.c`..`equipment_get_luck_growth_bonus.c` | `0x000457E4`..`0x000458B8` | `0x8016F8E4`..`0x8016F9B8` | 2-bit packed `item B20..B21` growth lane getters |
| `func_0019554C` | `game/accepted/library/src/lib/func_0019554C.c`, `game/scenarios/squad-member.c` | `0x0019554C` | scenario | Scenario enemy/NPC character record builder |
| `army/character.c` | `game/army/character.c` | host | host | Host editor preview adaptation of `character_init_stats_to_level` & `character_apply_level_up` |

### Verification & Edge Cases
- **Ogre Set / Firecrest `growthUnknown` Trap**: Retail Ogre Blade/Axe/Shield/Armor/Helm and Firecrest put `1` in `B20` bits `5:4` (`growthUnknown`), which is dead data in `character_apply_level_up`. Put growth bonuses in `growthHpStr`, `growthVit`, etc., or patch `character_apply_level_up` if activating `func_00045800`.
- **Named Characters & `classCopyMatch` (`B57`)**: Special named classes (e.g., `118` Berserker Asnabel) set `B57 = 6` (generic Berserker). While `secondary_class == 6`, `character_init_stats_to_level` uses record `118`'s history; once promoted to Black Knight (`secondary_class = 21 != 6`), `B57` no longer matches and history/stats follow class `21`.
