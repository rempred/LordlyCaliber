[Game systems index](game-systems.md)

# Damage

Technical reference for physical, alternate-physical, magical, combined-spell, Elem Pedra, and special-calculation HP damage/healing pipelines in *Ogre Battle 64* (US Rev 0).

## Pipeline Overview (`battle_compute_attack_amount`)

Ordinary damage (`calculation` `0` or `1`, plus scaled variants `2`, `7`, `8`, `10`) executes in accepted pure-C stages:

1. **Offense Power (`power`)**: Computed by `battle_compute_physical_attack_power` (STR physical), `battle_compute_dexterity_attack_power` (DEX beast/dragon physical), or `battle_compute_magic_attack_power` (INT magical), truncated to `s32` before passing as `float power` into `battle_compute_attack_amount` (`×1.5` for `calculation == 7`, `×1.6` for `calculation == 8`).
2. **Defense Score (`defense`)**: Computed inside `battle_compute_attack_amount` by `battle_compute_magic_defense_power` (`action_kind == 3` magic) or `battle_compute_physical_defense_power` (physical).
3. **Post-Defense Kernel (`battle_compute_attack_amount`)**: Subtracts `defense`, adds effective Luck differential (`actor_luck - target_luck`), multiplies by `(100 - resistance) / 100`, applies `0.90..1.10` (`±10%`) random variation, applies post-calculation overrides (`calculation` `2, 3, 4, 5, 6, 9, 10`), clamps to **`[1, 9999]`**, and checks separate physical `2×` critical (`battle_actor_roll_luck_advantage`).

```c
/* Exact pure-C kernel in game/accepted/library/src/lib/battle_compute_attack_amount.c */
luck_difference = (actor->luck + equipLck(actor)) - (target->luck + equipLck(target));
variation       = (flags & 2) ? 1.0f : (D_801CD108(10) + 100) / 100.0;   /* 0.90 .. 1.10 */
amount          = (int)((power - defense + luck_difference)
                      * (100.0f - resistance) / 100.0f
                      * variation);
/* Special calculation overrides (cases 2, 3, 4, 5, 6, 9, 10) run here before clamping */
amount          = clamp(amount, 1, 9999);
```

## Stage 1: Exact Offense (`power`) & Defense (`defense`) Formulas

Battle actor attributes (`+0x24..+0x2E`: `STR`, `VIT`, `INT`, `MEN`, `AGI`, `DEX`) reflect temporary Poison / Power Up / Power Down rebuilds (`battle_actor_apply_stat_modifier`). Signed equipment bonuses (`item B6..B11`) are summed from all 4 slots (`+0x36..+0x3C`) on every hit:

| Score | Pure-C Owner | Exact `f32` Formula (truncated to `s32` on return) | Notes |
|---|---|---|---|
| **Physical Power** | `battle_compute_physical_attack_power` | `((B49 + weaponSTR) / 6.0f) * ((STR + nonWeaponSTR + 50) / 50.0f) * ((DEX + equipDEX + 100) / 100.0f) * ((ctxA + 100.0f) / 100.0f)` | First weapon's `STR` (`D_801C8FB8`) joins `class.B49` (`physAtk`), scaling **twice as strongly** at `STR = 50` as armor/accessory `STR`! |
| **Alt Physical Power** | `battle_compute_dexterity_attack_power` | `((B49 + equipDEX) / 6.0f) * ((DEX + 50) / 50.0f) * ((VIT + equipVIT + 100) / 100.0f) * ((ctxA + 100.0f) / 100.0f)` | Used by beast/dragon/special physical techniques (e.g., Life Drain, Sonic Boom). All `equipDEX` joins `B49`. |
| **Physical Defense** | `battle_compute_physical_defense_power` | `(B51 / 20.0f) * ((VIT + equipVIT + 25) / 25.0f) * ((STR + equipSTR + 100) / 100.0f) * ((ctxD + 100.0f) / 100.0f)` | Uses `class.B51` (`physDef`); both `VIT` and `STR` raise Physical Defense. |
| **Magic Power** | `battle_compute_magic_attack_power` | `((B50 + equipINT) / 6.0f) * ((INT + 50) / 50.0f) * ((MEN + equipMEN + 100) / 100.0f) * ((ctxA + 100.0f) / 100.0f)` | Uses `class.B50` (`magAtk`); all 4 slots' `equipINT` join `B50`. |
| **Magic Defense** | `battle_compute_magic_defense_power` | `(B52 / 20.0f) * ((MEN + equipMEN + 25) / 25.0f) * ((INT + equipINT + 100) / 100.0f) * ((ctxD + 100.0f) / 100.0f)` | Uses `class.B52` (`magDef`); also subtracted from incoming **Healing**! |

## Context Modifiers (`ctxA` and `ctxD`)

Computed by `battle_compute_physical_attack_modifier` (physical `ctxA`), `battle_compute_magic_attack_modifier` (magic `ctxA`), and `battle_compute_target_defense_modifier` (`ctxD`):

| Factor | Physical `ctxA` (`battle_compute_physical_attack_modifier`) | Magic `ctxA` (`battle_compute_magic_attack_modifier`) | Defense `ctxD` (`battle_compute_target_defense_modifier`) | Details & Data Source |
|---|---:|---:|---:|---|
| **Terrain & Move Type** | `-5..+3` | `-5..+3` | `-5..+3` | `7 × 27` matrix at `z64 0x00239BE0` (`battle_compute_leader_class_bonus`); `Sky` (`1`) gets `0`. |
| **Formation Row (`D0`)** | `+5, 0, -5` | `+5, 0, -5` | `0` | Table `z64 0x00239D00` by action `D0`: melee/breath `+5` Front / `-5` Rear; bows/spells `+5` Rear / `-5` Front; Middle `0`. |
| **Character Element (`1..4`)** | `±4` | `±4` | `±4` | `D_801F6A14[atkElem][unit->element]` (`+4` match, `-4` opposed). Editable via `gameRules.elementAffinity`. |
| **Virtue (`5`) / Bane (`6`) Align** | `-5..+5` | `-5..+5` | `-5..+5` | `(Alignment - 50) * 0.1` for Virtue; `(50 - Alignment) * 0.1` for Bane. |
| **Weapon × Spell Element** | `0` | `±2` | `0` | `func_00234A88` (`z64 0x00239D14`, editable via `gameRules.weaponAffinity`). **Unarmed bug**: if caster holds *no* weapon (`weaponId == 0`), `func_00234A88` reads out-of-bounds (`Phys -65, Wind 0, Flame +16, Earth +8, Water +7, Virtue -36, Bane +93`)! |
| **Anti-Dragon (`B23`/`B24 & 1` or Dragoon)** | `+5` | `+5` | `+5` | Against Dragon targets (`B23 & 0x01` or Dragoon class) or Dragon attackers (`B24 & 0x01` or Dragoon). |
| **Leader Monster Affinity** | `+10` / `+15` | `+10` / `+15` | `+10` / `+15` | From unit's own living, unpetrified squad leader (`rules.set` `leaderAffinity`). |
| **Fatigue Penalty (`+0x3E`)** | `0/-5/-18/-40` | `0/-5/-18/-40` | `0/-5/-18/-40` | Subtracted at `70..79` (`-5`), `80..89` (`-18`), `>= 90` (`-40`). Soldiers zero `+0x3E` on import. |

## Stage 2: Luck, Resistance, Criticals, Miss-Half, and Special Modes

- **Luck Difference (`battle_compute_attack_amount`)**: `(actor->luck + sum(item.B12)) - (target->luck + sum(item.B12))` is added flat to `(power - defense)` *before* Resistance!
- **Resistance Cut (`(100 - resistance) / 100`)**:
  - `resistance = clamp(classRes[elem] + sum(itemRes[elem]) + defenderMatchupTerm, 0, 100)` (`50` baseline keeps **`50%`** of pre-resistance damage; `80` keeps **`20%`**; `0` keeps **`100%`**).
  - Dual-element codes map to a single resistance column in `battle_compute_attack_amount`: `9, 13 -> Wind (1)`, `10, 14 -> Flame (2)`, `11 -> Earth (3)`, `12 -> Water (4)`.
  - Drakonite (`element == 7`) and Healing (`flags & 1`) force `resistance = 0.0f` (`100%` kept).
- **Physical Double-Damage Critical (`battle_actor_roll_luck_advantage`, `z64 0x00237810`)**:
  - Tested on ordinary physical strikes and ranged `Shoot` (uses **raw `actor->luck` without `item B12`**!):
    ```c
    int chance = (source->luck - target->luck) / 2 + 5;   /* 5% at equal Luck; <= 0 never crits */
    if (chance > 0 && (rand() % 100) < chance) damage *= 2;
    ```
  - Failed physical hit -> `0` damage; failed damaging spell hit -> **half damage (`max(1, amount / 2)`)**.
- **Action Calculation Modes (`D4` primary / `D8` secondary in `g_battle_action_table`)**:
  - Pre-defense `power` multipliers: `7` -> `power *= 1.5` (Mirage Slash, Fatal Dance), `8` -> `power *= 1.6`.
  - Post-resistance `amount` overrides: `2` -> `amount /= 2` (Drakonite books), `3` -> `actor->hp / 20` (Throw a Kiss), `4` -> `target->hp / 2` (Pumpkin Smash/Shower), `5` -> `power / 6.0f` (Sonic Boom recoil), `6` -> `fixed_amount` (Life Drain heal = calculated damage before target HP cap!), `9` -> `actor->hp / 2` (Pumpkin Shower recoil), `10` -> `amount *= 0.8` (Wind Storm).
- **Soldier Charge (`func_00230A9C`)**: Multiplies `battle_compute_physical_attack_power` by `D_801F68D0[hitCount]` (`[0, 0.6, 0.8, 1.0, 1.3, 1.6, 2.0, 2.3, 2.6, 3.0]` for `0..9` sub-hits) before `battle_compute_attack_amount`.
- **Debug Flag `0xB2` (`178`)**: In `battle_compute_attack_amount`, if event flag `0xB2` is set, player side deals `clamp(amount * 4, 0, 9999)` and enemy side deals `0`.

## Modder reference

### Structured CLI & Editor Operations
- **Class attack/defense coefficients & resistances**: `{"op": "set", "table": "classes", "ids": [2], "values": {"physAtk": 55, "magAtk": 40, "physDef": 24, "magDef": 20, "resPhysical": 50}}`.
- **Equipment stats, resistances, combat Luck & dragon flags**: `{"op": "set", "table": "items", "ids": [1], "values": {"str": 12, "b12Raw": 5, "resPhys": 4, "b23Raw": 1, "b24Raw": 1}}`.
- **Per-attack formula, element & power scaling**: `{"op": "attack.set", "id": 55, "calculation": 1, "element": 1, "powerPercent": 125, "afterEffect": 2, "afterBasis": 0, "afterPercent": 50}`.
- **Global affinity, status modifier & resistance rules**: `{"op": "rules.set", "characterCardLuck": true, "leaderAffinity": {...}, "gameRules": {"elementAffinity": 4, "weaponAffinity": 2, "resistanceStrength": 100, "poisonStrength": 10, "powerUpStrength": 10, "powerDownStrength": 10}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Battle RAM | Role |
|---|---|---:|---:|---|
| `battle_compute_physical_attack_power` | `game/accepted/library/src/lib/battle_compute_physical_attack_power.c` | `0x00235754` | `0x801F2484` | Physical `power` (`B49 + weaponSTR`, `STR`, `DEX`, `ctxA`) |
| `battle_compute_dexterity_attack_power` | `game/accepted/library/src/lib/battle_compute_dexterity_attack_power.c` | `0x00235BB0` | `0x801F28E0` | Alternate physical `power` (`B49 + equipDEX`, `DEX`, `VIT`, `ctxA`) |
| `battle_compute_physical_defense_power` | `game/accepted/library/src/lib/battle_compute_physical_defense_power.c` | `0x002359A4` | `0x801F26D4` | Physical `defense` (`B51`, `VIT`, `STR`, `ctxD`) |
| `battle_compute_magic_attack_power` | `game/accepted/library/src/lib/battle_compute_magic_attack_power.c` | `0x00235DC8` | `0x801F2AF8` | Magical `power` (`B50 + equipINT`, `INT`, `MEN`, `ctxA`) |
| `battle_compute_magic_defense_power` | `game/accepted/library/src/lib/battle_compute_magic_defense_power.c` | `0x00235FE0` | `0x801F2D10` | Magical `defense` (`B52`, `MEN`, `INT`, `ctxD`) |
| `battle_compute_physical_attack_modifier` / `battle_compute_magic_attack_modifier` / `battle_compute_target_defense_modifier` | `game/accepted/library/src/lib/battle_compute_physical_attack_modifier.c`.. | `0x00234B54`.. | `0x801F1884`.. | Physical `ctxA`, Magical `ctxA`, and Defense `ctxD` |
| `battle_compute_attack_amount` | `game/accepted/library/src/lib/battle_compute_attack_amount.c` | `0x0023697C` | `0x801F36AC` | Final kernel (`power - defense + luck`, `100 - res`, `±10%`, `D4`/`D8` modes, `1..9999`) |
| `battle_actor_roll_luck_advantage` | `game/accepted/library/src/lib/battle_actor_roll_luck_advantage.c` | `0x00237810` | `0x801F4540` | Physical `2×` critical roll `5 + (atkLck - defLck) / 2` |
| `battle_resolve_single_attack_amount` | `game/accepted/library/src/lib/battle_resolve_single_attack_amount.c` | `0x00237750` | `0x801F4480` | Deterministic estimator (`flags | 2` -> `variation = 1.0`) for `Attack Weakest` |
| `attack-runtime.c` | `game/attacks/attack-runtime.c`, `attack-generic.c` | relocated | relocated | Editor attack extensions (`powerPercent`, `afterEffect`, `strikeCount`) |

### Verification & Edge Cases
- **Weaponless Spellcaster Out-of-Bounds Bug (`func_00234A88`)**: Giving a custom spellcasting class no weapon (`weaponId == 0`) triggers out-of-bounds table reads (`Bane +93%`, `Virtue -36%`, `Physical -65%` in `ctxA`). Always give spellcasters a staff/mace/dagger/fan unless exploiting or patching `func_00234A88`.
- **Healing Subtracts Target `Magic Defense`**: High `MEN`/`INT`/`magDef` on an ally reduces the HP they receive from `Healing` / `Healing Plus`!
