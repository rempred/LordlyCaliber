[Game systems index](game-systems.md)

# Automatic class changes

Technical reference for the four non-menu class transformation pipelines in *Ogre Battle 64* (US Rev 0): post-battle evolution (`battle_find_post_battle_class_change`), Soldier graduation (`battle_can_promote_soldier_to_character`), mid-battle attack conversions (`battle_find_triggered_class_change`), and scenario-clear death transformations (`scenario_end_update_fallen_transformations`).

## Post-Battle Execution Order (`battle_set_result_phase` -> `func_0021B894`)

At normal battle completion (`+0x6088 == 0`, not Training `0x08` and not scripted preservation `0x80197B60 != 0`):

1. **Phase 9 -> Phase 5**: Computes battle outcome `+0x6068`, settles Alignment (`battle_actor_write_back_record`), awards XP (`func_002190AC`), and applies level-ups (`battle_update_post_battle_rewards` -> `character_apply_level_up` + `battle_actor_sync_from_player_record` persistent stat reload).
2. **Phase 8 (Soldier Graduation)**: Increments leader graduation progress (`+0x37`) if eligible, then runs `battle_can_promote_soldier_to_character` -> `battle_promote_soldier_to_character`.
3. **Phase 7 (After-Battle Evolution)**: Scans all 20 battle actor slots once via `battle_find_post_battle_class_change` -> `battle_update_class_change_sequence` (does **not** require a level-up in that battle!).

## 1. After-Battle Evolution (`battle_find_post_battle_class_change`, 16 × 11-Byte Rows)

Table at z64 `0x00228E68` (Battle RAM `0x801E5B98`), exposed as `promotions.automatic.evolution`. Checked **in physical row order** (first match wins!) against living, unpetrified, player-side actors (`!(flags & 0x1103)`):

| Row | Source (`sec`) | Target | Elem (`+0x33`) | `STR` | `VIT` | `INT` | `MEN` | `AGI` | `DEX` | Alignment |
|---:|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `0` | `0x38` Young Dragon | `0x3D` Platinum Dragon | `8` (any) | — | `114` | `73` | `101` | — | — | `70..100` |
| `1` | `0x38` Young Dragon | `0x3E` Black Dragon | `8` (any) | `112` | — | `73` | — | — | `84` | `0..30` |
| `2` | `0x38` Young Dragon | `0x39` Thunder Dragon | `1` (Wind) | — | — | — | — | `61` | `81` | `25..75` |
| `3` | `0x38` Young Dragon | `0x3A` Red Dragon | `2` (Flame) | `108` | — | — | — | `61` | — | `25..75` |
| `4` | `0x38` Young Dragon | `0x3B` Earth Dragon | `3` (Earth) | — | `109` | — | `98` | — | — | `25..75` |
| `5` | `0x38` Young Dragon | `0x3C` Blue Dragon | `4` (Water) | — | — | — | `98` | — | `81` | `25..75` |
| `6` | `0x39` Thunder Dragon | `0x3F` Quetzalcoatl | `8` | — | — | — | — | `93` | `121` | `25..75` |
| `7` | `0x3A` Red Dragon | `0x40` Flarebrass | `8` | `156` | — | — | — | `93` | — | `25..75` |
| `8` | `0x3B` Earth Dragon | `0x41` Ahzi Dahaka | `8` | — | `157` | — | `130` | — | — | `25..75` |
| `9` | `0x3C` Blue Dragon | `0x42` Hydra | `8` | — | — | — | `138` | — | `121` | `25..75` |
| `10` | `0x3D` Platinum Dragon | `0x43` Bahamut | `8` | — | `162` | `105` | `133` | — | — | `75..100` |
| `11` | `0x3E` Black Dragon | `0x44` Tiamat | `8` | `160` | — | `105` | — | — | `124` | `0..25` |
| `12` | `0x45` Wyrm | `0x46` Wyvern | `8` | `140` | — | — | — | `124` | `102` | `10..70` |
| `13` | `0x47` Griffin | `0x48` Opinincus | `8` | — | — | — | `105` | `127` | `91` | `30..90` |
| `14` | `0x4B` Hellhound | `0x4C` Cerberus | `8` | `139` | `138` | — | `90` | — | — | `0..60` |
| `15` | `0x24` Angel Knight | `0x25` Seraph | `8` | — | — | `108` | `125` | — | `121` | `75..100` |

- **Row Priority Overlap**: Rows `0` and `1` precede `2..5`, so at Alignment `70..75` (`25..30`) Platinum/Black Dragon preempts elemental Dragon evolution—and if a later check fails on that matched row, `battle_find_post_battle_class_change` returns `0` without testing later rows!
- **Gear Check**: Every nonzero default item on the target class must exist in `0x80196B00` and either match a source default, match a currently worn item, or have `equipped < owned`. Thus Angel Knight -> Seraph only needs a spare **Baldr Mail (`0x00A9`)** (sharing Needle of Light `0x2D` and Kite Shield `0x8E` with Angel Knight).

## 2. Soldier Graduation (`battle_set_result_phase` -> `battle_can_promote_soldier_to_character` -> `battle_promote_soldier_to_character`)

### Progress Gain Formula (`character +0x37` on Squad Leader)
Requires `result +0x6068 == 0`, living unpetrified player leader (`flag 0x200`), not Training (`0x08`), not neutral encounter (`0x40`), not preservation (`0x80197B60 != 0`), and **squad is NOT the lead squad (`record[+2]`) of any active Legion at `0x801969B8`**:

```text
q       = floor(maxGroupHP / 3)
members = sum over living, unpetrified Soldier groups in squad of min(3, ceil(currentGroupHP / q))
gain    = 2 * members * (2 if squad carries Medal of Vigor [consumable 0x18 / 24] else 1)
leader.gradProgress (+0x37) = (leader.gradProgress + gain) & 0xFF
```

### Graduation Gates (`battle_can_promote_soldier_to_character`) & Result (`battle_promote_soldier_to_character`)
1. **Threshold & Clamp**: Requires `leader.+0x37 >= 100`; **immediately writes `99`** to `+0x37` before checking remaining gates (so a blocked graduation stays at `99`, ready for the next battle).
2. **Roster & Gear Gates**: Occupied player characters in `1..99` must be **`< 94`** (`93` max); rejects special fight `(0x801936A7 == 0x27 && 0x801976E8 == 0x1F)`; target class is **`0x02` Fighter** when `(leader.bodyCode (+0x14) ^ (carries Ansate Cross [0x19] ? 1 : 0)) == 0`, else **`0x04` Amazon**; requires **1 unequipped spare** (`owned > equipped`) of every target default item (`Short Sword, Chain Mail, Round Shield, Iron Helm` for Fighter; `Short Bow, Leather Armor, Bandanna` for Amazon).
3. **Commit & Centurion Counter (`+0x36`)**:
   - Resets `leader.+0x37 = 0`.
   - Adds **`+20`** (not doubled by Medal of Vigor!) to **`leader.+0x36`**, capped at **`99`**. Reaching `+0x36 == 99` satisfies the leader-graduation gate for **Centurion (`0x22`/`0x23`)** promotion!
   - Initializes a fresh character record (`1..99`) at `record[0].level` (`0x80193BD3`, set from scenario `ESET` `baseLevel`), deducts `1` Soldier from the chosen Soldier group (`n - 1` added to `0x80190F81`), and replaces that group in the squad.

## 3. Mid-Battle Attack Conversions (`battle_find_triggered_class_change`, 5 × 5-Byte Rows)

Table at z64 `0x00239D48` (Battle RAM `0x801F6A78`), exposed as `promotions.automatic.attacks`. Checks **surviving** (`0 < HP`), unpetrified targets against **persistent baseline** `STR`/`VIT` (excluding equipment and Power Up/Down), outside Training/preservation:

| Source (`sec`) | Target | Trigger Type | Baseline `STR` | Baseline `VIT` | Qualifying Retail Triggers |
|---|---|---:|---:|---:|---|
| `0x4E` Golem | `0x4F` Stone Golem | `0` (Petrify) | `104` | `129` | Gaze of Terror (`25`), Petrify (`38` hit, regardless of secondary roll), Ji'ylga's Bow (`B23 == 8` exact!) |
| `0x4F` Stone Golem | `0x50` Baldr Golem | `1` (Plasma) | `144` | `185` | `element == 10` (`Wind + Flame`): Plasma Ball (`110/111`), Plasma Storm (`112/113`) |
| `0x2D` Zombie (M) | `0x2F` Skeleton | `2` (Flame) | `0` | `0` | Resolved Flame (`element == 2`) damaging weapon or spell (`Fireball`, `Fire Storm`, `Fire Breath`, etc.) |
| `0x2E` Zombie (F) | `0x2F` Skeleton | `2` (Flame) | `0` | `0` | Same (`element == 2` nonlethal hit) |
| `0x2F` Skeleton | `0x30` Ghost | `1` (Plasma) | `0` | `0` | `element == 10` (`Plasma Ball` / `Plasma Storm` nonlethal hit) |

Player-side Zombies require inventory spares/defaults for Skeleton's **Halt Hammer (`49`)** and **Torn Cloth (`190`)**. Commit clears the 4 character equipment overrides (`+0x2A..+0x30 = 0`) so new class defaults apply.

## 4. Scenario-End Angel Knight & Zombie (`scenario_end_update_fallen_transformations` / `scenario_end_prepare_fallen_transformations`)

Runs at scenario completion (`state 0x1B`, except internal key `0x36`). Scans player roster `1..99` for dead characters (`currentHP == 0`), **excluding squad leaders (`+0x33 & 0x02`)**, where both `primary` and `secondary` class bytes have bit `0x10` in the 164-byte death-eligibility resource (`key 0x003188AE`, z64 `0x008ACB32`: generic human classes `0x02, 0x04..0x23` have `0x30`; special human classes `0x54..0x5E, 0x61, 0x72, 0x75..0x78, 0x7A..0x7C` have `0x10`/`0x1E` keeping primary identity):

1. **Female (`bodyCode != 0`) Angel Knight (`0x24`) Check** (`promotions.automatic.angel`):
   - Requires **unequipped spares (`owned > equipped`)** of all 3 items: **Needle of Light (`0x2D`)**, **Plate Mail (`0xA8`)**, and **Kite Shield (`0x8E`)** (worn gear on the corpse does NOT count!).
   - Requires permanent `INT >= 60`, `MEN >= 61`, `DEX >= 57`, `Alignment in [50, 100]`, and **`(rand() % 400) < Luck`** (~`Luck / 4`%; `Luck 40` ≈ `10%`).
2. **Zombie (`0x2D` Male / `0x2E` Female) Fallback**:
   - Tested for males (`bodyCode == 0`) or females who fail the Angel check.
   - Rolls **`(rand() % 10) < 3`** (`~30%`), then checks **Mastaba's Barrier** (`carried item 0x1E` / `30` in `0x8021C9C0` — note 32-bit shift bug aliases IDs `1..31` with `33..63` and `64..67` with `96..99`!). Grants 1 **Old Clothing (`0xCD`)** and heals `HP = maxHP`; unequipped grade-0 (`B2 == 0`) old gear is destroyed.
3. **Existing Undead Full Heal (`scenario_end_revive_undead_units`)**: Restores `currentHP = maxHP` on roster slots `1..94` with `secondary_class in 0x2D..0x30`.

## 5. Day / Night Stage Transformations (`stage_update_day_night_class_forms` & `func_0007e2e4`)

On stage maps, `stage_map_update_time_of_day_lighting` triggers `func_0012FE58(mode)` at **6:00 AM** (`mode = 1`, day form) and **6:00 PM** (`mode = 0`, night form). Stage load calls `func_0012FE58(2)` (syncs to `(g_stage_clock_hour - 6) < 12`), and stage exit (`func_00102fa0`) calls `func_0012FE58(3)` to restore World Map forms. World Map post-stage cleanup (`func_0007e2e4`, `z64 0x0007E2E4`) acts as a safety revert.

- **Retail rules (`2` pairs):**
  - **Biske (`0x5F` Lycanthrope <-> `0x60` Werewolf):** Day form `0x5F`, night form `0x60`, reverts to day form `0x5F` on stage exit, updates both `primary_class_id` (`+0x11`) and `secondary_class_id` (`+0x12`).
  - **Vampire (`0x2C` Coffin <-> `0x2B` Vampire):** Day form `0x2C` (stops squad/legion movement and sets `word_78 |= 0x80000`), night form `0x2B` (sets `word_78 |= 0x02000000`), keeps `primary_class_id` unchanged, reverts to night form `0x2B` on stage exit and World Map.
- **Custom rules (`up to 16 pairs`, including Generic Lycanthrope `0x03 <-> 0x2A` and custom classes `165..254`):**
  - Compiled in-place into `stage_update_day_night_class_forms` (`game/classes/day-night-transforms.c`) and `func_0007e2e4` (`game/classes/world-day-night-cleanup.c`), with automatic `army-capacity` symbol/bound composition and zero byte changes when left at retail defaults.
  - When `swapPortrait` is enabled, `primary_class_id` (`+0x11`) is updated only if `primary_class_id == old_class`, so generic classes swap portraits while unique/named characters keep their portraits.

## Modder reference

### Structured CLI & Editor Operations
- **Read / edit automatic evolution, attack-conversion, Angel Knight, and day/night rules**:
  - `{"op": "promotions", "includeAutomatic": true, "includeDayNight": true}`
  - `{"op": "promotion.set", "automatic": {"angel": "...", "attacks": "...", "evolution": "..."}}` (`angel`: 8-byte gate block; `attacks`: `5 × 5`-byte rows; `evolution`: `16 × 11`-byte rows).
  - `{"op": "promotion.set", "addGenericLycanthrope": true}` or `{"op": "promotion.set", "dayNight": [{"dayClass": 95, "nightClass": 96, "daytimeSleep": false, "swapPortrait": true, "worldMapNightForm": false}, ...]}` (also available via `domain` / `domain.set` `"dayNightTransforms"`).
- **Default gear & innate elements gating evolutions**: `{"op": "set", "table": "classes", "ids": [36, 37], "values": {"equipment0": 45, "equipment1": 168, "equipment2": 142}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `battle_find_post_battle_class_change` | `game/accepted/library/src/lib/battle_find_post_battle_class_change.c` | `0x00219730` | `0x801D6460` | 16-row evolution selector & spare-equipment check |
| `battle_update_class_change_sequence` | *(ASM only)* | `0x00219F0C` | `0x801D6C3C` | Phase-7 evolution actor replacement & persistent class commit |
| `battle_can_promote_soldier_to_character` | `game/accepted/library/src/lib/battle_can_promote_soldier_to_character.c` | `0x00214560` | `0x801D1290` | Soldier graduation predicate (`>= 100` -> `99` clamp, `< 94` roster, spare gear) |
| `battle_promote_soldier_to_character` | *(ASM only)* | `0x00213E30` | `0x801CE9A0` | Graduate Fighter/Amazon builder, `+0x37 = 0`, `+0x36 = min(+0x36 + 20, 99)` |
| `battle_find_triggered_class_change` | `game/accepted/library/src/lib/battle_find_triggered_class_change.c` | `0x00237AF8` | `0x801F4828` | 5-row attack-conversion selector (`0x00239D48`) |
| `battle_roster_change_actor_secondary_class` / `func_0023431C` | `game/accepted/library/src/lib/battle_roster_change_actor_secondary_class.c`, `func_0023431C.c` | `0x0023422C`, `0x0023431C` | `0x801F0F5C`, `0x801F104C` | Magic and physical mid-battle transformation writers |
| `scenario_end_update_fallen_transformations` / `scenario_end_prepare_fallen_transformations` | *(ASM only)* | `0x001B6538`, `0x001B7414` | overlay | Scenario-end Angel Knight & Zombie selector and Mastaba's Barrier builder |
| `scenario_end_revive_undead_units` | `game/accepted/library/src/lib/scenario_end_revive_undead_units.c` | `0x001B75DC` | overlay | Scenario-end undead HP restoration (`slots 1..94`) |
| `stage_update_day_night_class_forms` | `game/accepted/library/src/lib/stage_update_day_night_class_forms.c`, `game/classes/day-night-transforms.c` | `0x0012FE58` | `0x801DB718` | Stage day/night/exit class transforms (`mode 0..3`, up to 16 pairs) |
| `func_0007e2e4` | `game/accepted/library/src/lib/func_0007e2e4.c`, `game/classes/world-day-night-cleanup.c` | `0x0007E2E4` | `0x8019F354` | World Map post-stage cleanup & class revert |

### Verification & Edge Cases
- **Level-Up Clears `Power Up` Before Phase-7 Evolution**: If a Dragon/Monster hits `100` XP in the battle, `battle_update_post_battle_rewards` reloads persistent stats via `battle_actor_sync_from_player_record`, wiping temporary `Power Up` boosts before `battle_find_post_battle_class_change` runs.
- **Squad Leaders Never Turn Into Angel Knights or Zombies**: Persistent `+0x33 & 0x02` skips `scenario_end_update_fallen_transformations` completely; test Angel Knight / Zombie changes on non-leader members!
