[Game systems index](game-systems.md)

# Accuracy and evasion

Technical reference for hit/evasion score computation (`func_002361EC` / `battle_compute_evasion_power`), final hit-threshold calculation (`battle_compute_hit_chance`), guaranteed-hit states, shield/parry `GUARD!` vs `MISS!` presentation, and special-attack accuracy bypasses in *Ogre Battle 64* (US Rev 0).

## Hit Check Pipeline

Ordinary physical strikes, projectile attacks, Soldier multi-group Charge (`func_00230A9C`), and status/offensive spells execute a 3-step pure-C check:

1. **Attacker Accuracy Score (`num = func_002361EC(attacker)`)**
2. **Target Evasion Score (`den = func_002363FC(target)`)**
3. **Final Hit Threshold (`H = func_002365BC(attacker, target, num, den)`) & Roll (`(R % 100) < H`)**

```c
/* Accepted pure C: func_002361EC.c (divides by 55.0f) & battle_compute_evasion_power.c (divides by 50.0f) */
s32 num = (s32)((float)(atkDex + equipDex + 50)
              * ((float)(atkAgi + equipAgi + 100) / 55.0f)
              * ((atkContext - atkFatiguePenalty + 100.0f) / 100.0f));

s32 den = (s32)((float)(defAgi + equipAgi + 50)
              * ((float)(defDex + equipDex + 100) / 50.0f)
              * ((func_00235610(target) + 100.0f) / 100.0f));  /* func_00235610 includes Fatigue */
```

Notice the intentional divisor asymmetry (`55.0f` for Accuracy vs `50.0f` for Evasion): at identical `AGI == DEX == 100` and neutral conditions, `num = 545` while `den = 600` (`545 / 600 = 90.8%`).

## Final Hit Threshold (`battle_compute_hit_chance`)

Accepted pure-C `func_002365BC(a, b, num, den)` (z64 `0x002365BC`, Battle RAM `0x801F32EC`):

```c
if (is Petrified(b) || is Asleep(b) || is Paralyzed(b)) return 100;
if (b->secondary_class_id == 1)                         return 100;  /* Soldiers never evade */

effLckDiff = (a->luck + equipLck(a)) - (b->luck + equipLck(b));
p = (s32)((float)num / (float)den * (float)(100 + effLckDiff));
if (battle_actor_is_side_zero(a)) p += 10;                           /* +10% player-side hit bonus! */
p = clamp(p, 0, 100);
/* Debug flag 0xB2 forces 100 for player side and 0 for enemy side */
```

- **Player-Side `+10%` Bonus**: `battle_actor_is_side_zero(a)` adds a flat **`+10` percentage points** to `H` for player units (`side == 0`) on every attack, offsetting the `55` vs `50` score divisor asymmetry!
- **Failed Spell vs Physical Hit**: A physical attack that fails `(R % 100) < H` deals `0` damage (`GUARD!` or `MISS!`); a damaging spell that fails its check still lands for **half damage (`max(1, amount / 2)`)**.

### RNG Mixing for Primary vs Secondary Rolls
- **Primary hit check**: Mixes three 15-bit `rand()` (`func_0002CBCC`) outputs into `R = ((r1 << 18) & 0x0C000000) | (r2 << 15) | r3`, and succeeds iff `(R % 100) < H`.
- **Soldier Charge inner sub-member checks (`func_00230A9C`)**: Each living Soldier sub-member (`up to 9`) rolls `func_00022e60() % 100 < innerH`.
- **Secondary status condition rolls (`func_0022D14C`)**: `condition == 2` no extra roll; `condition == 5` fires whenever primary hit succeeded (`100%` on hit, e.g., Earthquake / hostile Throw a Kiss Power Down); `condition == 4` rolls `(R % 100) < trunc(H / 2)`; `condition == 11` rolls `(R % 100) < trunc(H / 4)`.

## Context, Fatigue, Poison, and Leader Modifiers

| Modifier | Hit / Evasion Impact | Notes |
|---|---|---|
| **Terrain (`battle_compute_leader_class_bonus`)** | `-5` to `+3` (`z64 0x00239BE0`) | Ground units read `7 × 27` combat terrain table; `Sky` (`moveType == 1`) always gets `0`. |
| **Fatigue (`actor +0x3E`)** | `0` (`<70`), `-5` (`70..79`), `-18` (`80..89`), `-40` (`>=90`) | Subtracted from condition percentage. Soldiers zero battle Fatigue on actor import. |
| **Leader Monster Affinity** | `+10` or `+15` (`battle_compute_evasion_modifier` / `battle_compute_leader_class_bonus`) | Applied when squad's own leader is alive, unpetrified, and matches monster group (`rules.set` `leaderAffinity`). |
| **Poison / Power Up / Down** | `-10%` / `±10%` per stack on baseline `DEX`, `AGI`, and `Luck` | Rebuilt into actor `+0x2C`, `+0x2E`, `+0x30` by `battle_actor_apply_stat_modifier`. |

## `GUARD!` vs `MISS!` Presentation (`func_00201584`)

`GUARD!` is **not** a separate block roll or damage reduction mechanic. When a physical attack misses (`(R % 100) >= H`), pure-C `func_00201584(targetPrimaryClass, targetSecondaryClass)` (z64 `0x00201584`, RAM `0x801BE114`) selects **`1` (`GUARD!`)** for classes with shield/parry poses (`rawMode = 2`) or **`0` (`MISS!`)** for dodge-only classes (`rawMode = 1`).

### Special Accuracy Overrides
- **Gaze of Terror (`D5 == 3` shield override in `func_0022D14C`, `z64 0x0022DCEC..0x0022DD44`)**: Ignores `H`; fails (`0%`) if any of the target's 4 equipment slots holds `equipType == 0x0E` (Light Shield) or `0x0F` (Heavy Shield), and auto-succeeds (`100%` primary hit before Petrification immunity) if unshielded.
- **Beneficial Ally Actions (`Healing`, friendly `Throw a Kiss`)**: Auto-hit (`100%`).

## Modder reference

### Structured CLI & Editor Operations
- **Class `AGI` / `DEX` bases & growth**: `{"op": "set", "table": "classes", "ids": [11], "values": {"agiBase": 58, "dexBase": 56, "agiGrowth": 4, "dexGrowth": 4}}`.
- **Equipment `AGI`, `DEX`, and combat `LCK` (`b12Raw`)**: `{"op": "set", "table": "items", "ids": [244], "values": {"agi": 10, "dex": 8, "b12Raw": 4}}`.
- **Attack hit chance & secondary status roll condition**: `{"op": "attack.set", "id": 38, "chance": 100, "condition": 4}`.
- **Leader monster affinity & Fatigue/status rules**: `{"op": "rules.set", "leaderAffinity": {...}, "gameRules": {"fatigueRate": 100, "poisonStrength": 10, "powerUpStrength": 10, "powerDownStrength": 10}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `func_002361EC` | `game/accepted/library/src/lib/func_002361EC.c` | `0x002361EC` | `0x801F2F1C` | Attacker Accuracy score (`DEX` primary, `AGI / 55.0f`, terrain, Fatigue) |
| `battle_compute_evasion_power` | `game/accepted/library/src/lib/battle_compute_evasion_power.c` | `0x002363FC` | `0x801F312C` | Target Evasion score (`AGI` primary, `DEX / 50.0f`, `battle_compute_evasion_modifier`) |
| `battle_compute_hit_chance` | `game/accepted/library/src/lib/battle_compute_hit_chance.c` | `0x002365BC` | `0x801F32EC` | Final hit threshold `H` (status/Soldier `100%`, Luck ratio, `+10` player bonus, `0..100`) |
| `battle_compute_evasion_modifier` / `battle_compute_leader_class_bonus` | `game/accepted/library/src/lib/battle_compute_evasion_modifier.c`, `battle_compute_leader_class_bonus.c` | `0x00235610`, `0x002347B8` | `0x801F2340`, `0x801F14E8` | Evasion/Accuracy terrain, leader affinity, and Fatigue helpers |
| `func_00201584` | `game/accepted/library/src/lib/func_00201584.c` | `0x00201584` | `0x801BE114` | Class `GUARD!` (`1`) vs `MISS!` (`0`) animation selector |
| `func_0022BFF8` / `func_0022D14C` | `game/accepted/library/src/battle/func_0022BFF8.c`, `func_0022D14C.c` | `0x0022BFF8`, `0x0022D14C` | `0x801E8D28`, `0x801E9E7C` | Ranged physical and magic/status hit-roll executors |
| `lc_leader_affinity` | `game/tools/leader-affinity.c` | relocated | relocated | Editable leader-to-monster-group bonus lookup |

### Verification & Edge Cases
- **Asymmetric Player `+10%` Hit Bonus**: When testing identical classes against each other in `routine.check` or live battles, remember `battle_compute_hit_chance` adds `+10` to `p` only when the attacker is on `side 0` (player side)!
- **Shield Item vs `GUARD!` Pose**: `func_00201584` checks class animation capability (`primary`/`secondary` class), whereas Gaze of Terror (`func_0020C3B4`) scans actual equipped items for `equipType` `14` or `15`.
