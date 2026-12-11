[Game systems index](game-systems.md)

# Elements and resistances

Technical reference for character innate Element (`+0x1A`), action/weapon/spellbook element resolution, the 5×5 elemental affinity matrix, weapon-spell synergy, and Physical/Elemental/Virtue/Bane resistance mitigation in *Ogre Battle 64* (US Rev 0).

## Element ID Encodings

| ID | Character `+0x1A` (`0..4`) | Class `B58` (`classes.element`) | Item `B1` (`items.element`) | Attack `D1` (`attacks.element`) |
|---:|---|---|---|---|
| `0` | None (neutral; Soldier/Undead/Golem) | Physical / None | Physical | Physical |
| `1` | Wind | Wind | Wind | Wind |
| `2` | Flame | Flame | Flame | Flame |
| `3` | Earth | Earth | Earth | Earth |
| `4` | Water | Water | Water | Water |
| `5` | *(invalid — overflows 5×5 table)* | — | Virtue | Virtue |
| `6` | *(invalid — overflows 5×5 table)* | — | Bane | Bane |
| `7` | *(invalid)* | — | Drakonite | Drakonite (`0` Resistance!) |
| `8` | — | — | Variable (Plain Spellbook) | Resolved by template (`func_0022EF50`) |
| `9..14` | — | — | — | Dual combined-spell codes (`9` Wind+Water, `10` Wind+Flame, `11` Flame+Earth, `12` Earth+Water, `13` Wind+Bane, `14` Flame+Bane) |
| `15`, `255` | — | `255` = Random `1..4` at creation | — | From equipped weapon (`15` or `255`) |

## Character Innate Element (`character +0x1A` -> `actor +0x33`)

- **Creation (`character_init_stats_to_level`)**: Reads class `B58` (`statOff+58`) via the `B57` class-copy rule. If `B58 == 0xFF`, assigns `(func_0002CBCC() % 4) + 1` (`1..4`); otherwise copies `B58` verbatim. Never changed by promotion or evolution.
- **Three Runtime Consumers**:
  1. **5×5 Element Matchup (`D_801F6A14`)** in offense context (`battle_compute_physical_attack_modifier` / `battle_compute_magic_attack_modifier`), defense context (`battle_compute_target_defense_modifier`), and elemental resistance (`battle_compute_attack_amount`).
  2. **Plain Spellbook (`0x00F3`) Element Conversion (`attack_resolve_effective_category`)**: Adds `actor->element` (`1..4`) to `0x00F3` -> `0x00F4..0x00F7` (`Book of Wind..Water`); `0` falls back to front-row action (`B43`).
  3. **Young Dragon Evolution (`battle_find_post_battle_class_change`)**: Rows `2..5` match `actor->element` (`1..4`) for Thunder/Red/Earth/Blue Dragon.

## 5×5 Elemental Matchup Matrix (`D_801F6A14`, `z64 0x00239CE4`)

Opposed pairs are **Wind (1) ↔ Earth (3)** and **Flame (2) ↔ Water (4)**. Retail magnitude `M = 4` (editable via `rules.set` `gameRules.elementAffinity`):

| Attack Element \ Unit Element | `0` None | `1` Wind | `2` Flame | `3` Earth | `4` Water |
|---|---:|---:|---:|---:|---:|
| **`0` Physical** | `0` | `0` | `0` | `0` | `0` |
| **`1` Wind** (`9, 13`) | `0` | **`+4`** | `0` | **`-4`** | `0` |
| **`2` Flame** (`10, 14`) | `0` | `0` | **`+4`** | `0` | **`-4`** |
| **`3` Earth** (`11`) | `0` | **`-4`** | `0` | **`+4`** | `0` |
| **`4` Water** (`12`) | `0` | `0` | **`-4`** | `0` | **`+4`** |

- **Triple Application**: Matching/opposed elements adjust attacker Power condition (`±4%`), defender Defense condition (`±4%`), **and** defender Elemental Resistance (`±4` points)!
- **Virtue (`5`) & Bane (`6`)**: Replace `D_801F6A14` with `(Alignment - 50) * 0.1` for Virtue and `(50 - Alignment) * 0.1` for Bane (`-5..+5`) in all three places.

## Attack Element & Spell-Weapon Synergy (`func_0022EF50` & `func_00234A88`)

1. **Weapon-based attacks (`D1 == 15` or `255`)**: Use first equipped weapon's `B1` (`0` Physical if unarmed).
2. **Template spells (`D1 == 8`, IDs `45..48, 145`)**: Check first equipped **Spellbook** (`equipment_find_spellbook`) first; only if none is worn, check first equipped **Weapon** (`equipment_find_weapon`). Drakonite books (`0xF9..0xFC`) resolve to actions `99..102` (`D1 == 7`).
3. **Auto-T2 (`49` Evocation, `50` Ninja Art)**: Evaluates `57, 65, 73, 81, 93` against the target via `battle_resolve_single_attack_amount` and casts the highest-damage spell.
4. **Weapon × Spell Synergy (`func_00234A88`, `7 × 7` table at `z64 0x00239D14`)**: Adds **`+2%`** to Magic Power `ctxA` when first weapon's element matches the spell, **`-2%`** when opposed (`gameRules.weaponAffinity`). **Unarmed bug**: When `weaponId == 0`, `func_00234A88` reads before the table (`Phys -65, Wind 0, Flame +16, Earth +8, Water +7, Virtue -36, Bane +93`).

## Resistance Formula (`battle_compute_attack_amount`)

Class records store 7 unsigned resistance bytes (`statOff + B24..B30`, retail `40..96` for playable/monster classes, ~`45..50` human baseline); items store 7 signed modifiers (`statOff + B13..B19`):

```c
/* Accepted pure C: game/accepted/library/src/lib/battle_compute_attack_amount.c */
resistance = clamp(classRes[col] + sum(itemRes[col] for 4 slots) + defenderMatchupTerm, 0.0f, 100.0f);
damageKept = (100.0f - resistance) / 100.0f;
```

- **Percentage Kept**:
  - `resistance = 0` (Drakonite `D1 == 7` or Healing `flags & 1`) -> **`100%` kept** (`1.00×`)
  - `resistance = 45` -> **`55%` kept** (`0.55×`)
  - `resistance = 50` -> **`50%` kept** (`0.50×`, typical human baseline)
  - `resistance = 75` -> **`25%` kept** (`0.25×`)
  - `resistance = 100` -> **`0%` kept** (clamped to `1` HP minimum)
- **Dual-Element Combined Spells (`9..14`) Use One Primary Resistance Column**:
  - `9` (Ionosphere/Atmosphere/Deep Sleep) & `13` (Infest/Inferno/Black Breeze) -> **Wind (`1`)** resistance!
  - `10` (Plasma Ball/Storm, Bind Flare) & `14` (Dark Blaze/Flame, Doom) -> **Flame (`2`)** resistance!
  - `11` (Lava Shot/Flow, Poison Plant) -> **Earth (`3`)** resistance!
  - `12` (Clay Assault, Blue Spiral, Poison Lime) -> **Water (`4`)** resistance!
- **Global `resistanceStrength` Rule**: Scales `resistance` by `resistanceStrength / 100.0f` (`0%` disables resistance reduction; `100%` = retail).

## Modder reference

### Structured CLI & Editor Operations
- **Class default element & 7 resistances**: `{"op": "set", "table": "classes", "ids": [12], "values": {"element": 255, "resPhysical": 44, "resWind": 55, "resFire": 55, "resEarth": 55, "resWater": 55, "resVirtue": 50, "resBane": 50}}`.
- **Item element & 7 resistance bonuses**: `{"op": "set", "table": "items", "ids": [13], "values": {"element": 4, "resFire": 4, "resWater": -1}}`.
- **Attack element & dynamic template spell links**: `{"op": "attack.set", "id": 45, "spellLinks": {"1": 55, "2": 63, "3": 71, "4": 79, "5": 87, "6": 91}}`.
- **Global elemental & resistance scaling**: `{"op": "rules.set", "gameRules": {"elementAffinity": 4, "weaponAffinity": 2, "resistanceStrength": 100}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `character_init_stats_to_level` | `game/accepted/library/src/lib/character_init_stats_to_level.c` | `0x0004501C` | `0x8016F11C` | Initializes character `+0x1A` from class `B58` (`0xFF` -> `1..4` random) |
| `func_0022EF50` / `attack_resolve_effective_category` | `game/accepted/library/src/battle/func_0022EF50.c`, `src/lib/attack_resolve_effective_category.c` | `0x0022EF50`, `0x0004440C` | `0x801EBC80`, `0x8016E50C` | Template spell & Plain Spellbook (`0xF3 + elem`) element resolution |
| `func_00234A88` | `game/accepted/library/src/lib/func_00234A88.c` | `0x00234A88` | `0x801F17B8` | `±2%` weapon-spell synergy (`z64 0x00239D14`) |
| `battle_compute_magic_attack_modifier` | `game/accepted/library/src/lib/battle_compute_magic_attack_modifier.c` | `0x002351D4` | `0x801F1F04` | Offense context `D_801F6A14` lookup |
| `battle_compute_attack_amount` | `game/accepted/library/src/lib/battle_compute_attack_amount.c` | `0x0023697C` | `0x801F36AC` | Resistance lookup (`0..6`, dual mapping `9..14`, `0` Drakonite) & `(100 - res)/100` cut |
| `func_000be27c` | `game/accepted/library/src/lib/func_000be27c.c` | `0x000BE27C` | `0x801D181C` | Army UI resistance display sum |
| `attack-select.c` | `game/attacks/attack-select.c` | relocated | relocated | Editor adaptation of `func_0022EF50` / `spellLinks` |

### Verification & Edge Cases
- **Never Set Character `+0x1A` Above `4`**: `D_801F6A14` is `5 × 5`; values `> 4` read out-of-bounds `.rodata` bytes.
- **Physical Resistance (`B24` / `B13`) Cuts Physical Hits by ~Half too**: Because ordinary classes have `resPhysical` ~`45..55`, a `(power - defense)` of `22` against `resPhysical = 52` deals `22 * 0.48 = 10` HP!
