[Game systems index](game-systems.md)

# Alignment

Technical reference for character Alignment storage (`+0x1B`), kill-based shifts (`battle_compute_alignment_delta`), post-battle squad convergence (`battle_adjust_side_zero_alignments`), consumable shifts, and downstream combat/promotion/stronghold consumers in *Ogre Battle 64* (US Rev 0).

## Storage & Runtime Lifecycle

| Representation | Location & Width | Role |
|---|---|---|
| **Class default Alignment** | `statOff + B31` (`u8`, `classes.alignment`, `0..100`) | Copied once at character creation (`character_init_stats_to_level` via `B57` rule). |
| **Persistent character record** | `0x80193BC0 + id * 0x38 + 0x1B` (`u8`, `0..100`; `0x80195560 + id * 0x34 + 0x1B` enemy) | Durable Alignment; displayed as `Lawful` (`67..100`), `Neutral` (`34..66`), `Chaotic` (`0..33`), or exact numeric value when `squadMenuAlignment` is enabled. |
| **Battle actor active / reference** | `actor +0x34` (`u8` live) and `actor +0x3F` (`u8` battle-start snapshot) | Playback clamps cumulative kill shifts to `[ref - 20, ref + 20]` before phase-5 convergence. |

## Per-Kill Alignment Formula (`battle_compute_alignment_delta`)

Executed in accepted pure C (`game/accepted/library/src/lib/battle_compute_alignment_delta.c`, z64 `0x00233210`, Battle RAM `0x801EFF40`) when player actor `a` (`playerSquad < 30`) lands a lethal hit on enemy actor `b`:

### Immunities & Zero-Change Exclusions
Returns `0` immediately if:
- Training (`func_0020BF7C`) or special/preservation battle (`func_0020BF8C`) is active.
- Killer `a->primary_class_id` is in `0x51..0x53` (`81..83` early Magnus classes).
- Either killer `a` **or** victim `b` has `secondary_class == 1` (**Soldier kills and killing Soldiers never shift Alignment**).

### Three Additive Terms & Per-Kill Cap
```text
rawDelta = alignTerm(a.alignment - b.alignment)
         + levelTerm(a.level - b.level)
         + tacticTerm[currentTactic]
clamped  = clamp(rawDelta, -alignmentCap, +alignmentCap)     # retail alignmentCap = 5
newAlign = clamp(a.alignment + clamped, 0, 100)              # also bounded within ±20 of actor +0x3F
```

1. **Alignment Difference Term (`D_801F69D0[11][2]`, `da = a.alignment - b.alignment`, z64 `0x00239CA0`)**:

| `a.align - b.align` | `>= 51` | `41..50` | `31..40` | `21..30` | `11..20` | `-10..10` | `-20..-11` | `-30..-21` | `-40..-31` | `-50..-41` | `<= -51` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **`alignTerm`** | **`+4`** | **`+3`** | **`+2`** | **`+1`** | **`0`** | **`-1`** | **`0`** | **`+1`** | **`+2`** | **`+3`** | **`+4`** |

*(Killing enemies of similar Alignment `[-10..+10]` pulls `-1` toward Chaos; large Alignment gaps in **either** direction push `+1..+4` toward Law!)*

2. **Level Difference Term (`D_801F69E8[11][2]`, `dl = a.level - b.level`, z64 `0x00239CB8`)**:
   - Killing higher-level enemies (`dl < 0`) adds **positive** points (Lawful shift: up to `+5` at `dl <= -7`); killing lower-level enemies (`dl > 0`) subtracts **negative** points (Chaotic shift: down to `-5` at `dl >= +5`; equal level `dl == 0` -> `-1` / `0` per table threshold).
3. **Tactic Term (`D_801F6A00[4]`, z64 `0x00239CD0`, editable via `rules.set` `gameRules`)**:
   - `0` Autonomous (`tacticAuto`): **`-1`**
   - `1` Attack Strongest (`tacticStrong`): **`0`**
   - `2` Attack Leader (`tacticLeader`): **`+1`**
   - `3` Attack Weakest (`tacticWeak`): **`0`**

## Post-Battle Squad Convergence (`battle_adjust_side_zero_alignments`)

Executed once in phase 5 (`game/accepted/library/src/lib/battle_adjust_side_zero_alignments.c`, z64 `0x002333B4`, Battle RAM `0x801F00E4`) before XP/evolution, outside Training/preservation:

1. Computes `avg = trunc(sum(u.alignment) / n)` over **all** non-Soldier player actors in the battle (including dead or petrified members in `sum` and `n`).
2. For each **living, non-petrified**, non-Soldier player actor, computes `d = avg - u.alignment` and shifts `u.alignment` toward `avg` via `D_801F6A04[7][2]` (z64 `0x00239CD4`):
   - `d >= 30 -> +3`, `d >= 20 -> +2`, `d >= 10 -> +1`, `-9 <= d <= 9 -> 0`, `d <= -10 -> -1`, `d <= -20 -> -2`, `d <= -30 -> -3` (clamped to `[0, 100]`).
3. `battle_actor_write_back_record` writes final `actor->alignment` back to `character->alignment` (`+0x1B`).

## Consumable & Downstream Consumers

- **Consumable Shifts (`func_00041098` / `game/consumables/effects.c`)**:
  - **Scroll of Discipline (`17`)**: `+ (rand() % 3) + 1` (`+1..+3` Alignment, cap `100`).
  - **Urn of Chaos (`18`)**: `- ((rand() % 3) + 1)` (`-1..-3` Alignment, floor `0`).
- **Downstream Consumers**:
  1. **Manual Class-Change Gates (`func_000BEDB8`)** & **Post-Battle Evolution (`battle_find_post_battle_class_change`)** & **Angel Knight Creation (`scenario_end_update_fallen_transformations`, `50..100`)**.
  2. **Virtue (`5`) & Bane (`6`) Combat Scaling (`battle_compute_magic_attack_modifier`, `battle_compute_target_defense_modifier`, `battle_compute_attack_amount`)**: `trunc((Alignment - 50) * 0.1)` (`-5..+5`) to offense context, defense context, and Virtue/Bane resistance.
  3. **Stronghold Takeover Chaos Frame (`func_0012FBB8`)**: Averages squad members' `+0x1B` Alignment (`1..98`, Soldiers excluded; empty fallback `50`) against `(siteMorale & 0x7F)`.

## Modder reference

### Structured CLI & Editor Operations
- **Tactic Alignment deltas, per-kill cap, and numeric UI display**:
  - `{"op": "rules.set", "squadMenuAlignment": true, "gameRules": {"tacticAuto": -1, "tacticStrong": 0, "tacticLeader": 1, "tacticWeak": 0, "alignmentCap": 5}}` (`alignmentCap: 0` disables all kill-based Alignment shifts!).
- **Class initial Alignment**: `{"op": "set", "table": "classes", "ids": [6], "values": {"alignment": 30}}`.
- **Promotion & evolution Alignment windows**: `{"op": "promotion.set", "classId": 19, "gates": {"alignmentMin": 60, "alignmentMax": 100}}`.
- **Scroll of Discipline / Urn of Chaos magnitudes**: `{"op": "consumable.effect.set", "id": 17, "model": {...}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `battle_compute_alignment_delta` | `game/accepted/library/src/lib/battle_compute_alignment_delta.c` | `0x00233210` | `0x801EFF40` | Per-kill Alignment delta (`D_801F69D0`, `D_801F69E8`, `D_801F6A00`, `±5` cap) |
| `battle_adjust_side_zero_alignments` | `game/accepted/library/src/lib/battle_adjust_side_zero_alignments.c` | `0x002333B4` | `0x801F00E4` | Post-battle squad Alignment convergence (`D_801F6A04`) |
| `battle_actor_write_back_record` | `game/accepted/library/src/battle/battle_actor_write_back_record.c` | `0x0021C140` | `0x801D8E70` | Writes battle `actor->alignment` back to persistent `+0x1B` |
| `func_0012FBB8` | `game/accepted/library/src/lib/func_0012fbb8.c` | `0x0012FBB8` | `0x801DB478` | Squad average `+0x1B` reader for stronghold takeover Chaos Frame |
| `func_00041098` | `game/accepted/library/src/lib/func_00041098.c` | `0x00041098` | `0x8016B198` | Consumable item dispatcher (`17` Scroll of Discipline, `18` Urn of Chaos) |
| `func_00046358` | `game/accepted/library/src/lib/func_00046358.c` | `0x00046358` | `0x80170458` | Alignment band helper (`Chaotic` / `Neutral` / `Lawful` speech & UI) |
| `alignment-*.s` | `game/tools/alignment-module.s`, `alignment-bootstrap.s` | relocated | relocated | Numeric Alignment readout on squad organization screens (`squadMenuAlignment`) |

### Verification & Edge Cases
- **Dead Members Still Pull Convergence Mean**: In `battle_adjust_side_zero_alignments`, dead/petrified non-Soldier squadmates contribute their `+0x34` Alignment to `sum / n`, even though only living, unpetrified members receive the convergence write!
- **Enemy Squad Alignment Comes From Class `B31`**: Newly built ESET enemies initialize `+0x1B` from their class's `alignment` (`B31`), so editing enemy class `alignment` directly shifts player kill-Alignment deltas (`da`).
