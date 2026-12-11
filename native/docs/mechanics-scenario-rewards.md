[Game systems index](game-systems.md)

# Scenario rewards

Technical reference for mission-completion Goth (`func_001390f0` + `stage_site_sum_liberated_base`) and Soldier Reserve (`stage_site_calc_bonus_soldiers`) settlement formulas, stronghold flag selection, rounding/wrapping, and `rules.set` divisors in *Ogre Battle 64* (US Rev 0).

## Stronghold Selection Rule (`siteFlags & 0x0002`)

At mission completion (`func_001390f0`, z64 `0x001390F0`, Scenario RAM `0x801E49B0`, delta `+0x800AB8C0`), the settlement owner first marks any final liberated stronghold with `0x0002` (clearing `0x0004`), then scans `0..liveSiteCount-1` (`u32[0x801F1070]`) across the 36-byte runtime site table at `0x801951B0`:

- Every live site whose flags halfword `+0x1C` has **`(flags & 0x0002) != 0`** (player-held at mission clear, including sites that started allied in `SCINCSV` and were never lost!) contributes to **both** Goth population and Soldier Reserves.
- Enemy-held (`0x0004` without `0x0002`) and neutral (`0x0000`) sites at mission end contribute `0`.
- Internal scenario key `54` (`0x36`) runs the calculations into `0x8021C744` / `0x8021C748` for display scratch but bypasses adding to wallet or reserves.

## 1. Goth Settlement Formula (`func_001390f0` & `stage_site_sum_liberated_base`)

Let:
- `B = u16BE[z64 0x0013C55A + 12 * stagedScenarioKey]` (`baseGoth` from the 65-row scenario metadata table at `0x0013C550`, retail `0..7870`; keys `10, 22, 35, 62` have `B = 0`).
- `P = func_00127BFC()` = sum of `u16BE population (+0x20)` across all live sites with `flags & 0x0002`.
- `CF = u8[0x801936A9]` (current Chaos Frame `0..100`; **town Morale is NOT used in Goth**!).

```text
if CF < 50:
    popBonus = trunc((50 - CF) * P / gothLowDivisor)       # retail gothLowDivisor  = 25
else:
    popBonus = trunc((CF - 50) * P / gothHighDivisor)      # retail gothHighDivisor = 50

calculatedGoth = B + popBonus
Goth (0x80196A6C) = min(9999999, oldGoth + calculatedGoth) # 0x0098967F wallet cap
```

- **V-Shaped Asymmetry Around `CF == 50`**: At `CF == 50`, `popBonus == 0` (only base `B` is paid). Below `50`, the tribute divisor is **`25`**, growing **twice as fast** per point of distance from `50` as the high-CF support bonus (divisor **`50`**)!

## 2. Soldier Reserve Settlement Formula (`stage_site_calc_bonus_soldiers`)

For **each** player-held site (`flags & 0x0002`) individually (rounded per town *before* summing!):

1. **Effective Morale (`rawMorale = u8[site + 0x1E]`)**:
   - `rawMorale == 0xFF` -> `effectiveMorale = 50` (ignores bit 7 sentinel).
   - Otherwise -> `effectiveMorale = rawMorale & 0x7F` (strips `takeoverPenalty` bit 7!).
2. **Exact IEEE-754 Single-to-Double Order (`z64 0x00127C50..0x00127D2F`)**:
   ```text
   weighted     = trunc_f64( double( f32(population) * f32(f32(effectiveMorale) / 100.0f) ) * 0.01 )
   townSoldiers = soldierMinimum if weighted == 0 else weighted      # retail soldierMinimum = 1
   ```
   *(For all retail populations `0..704` and `effectiveMorale 0..127`, this equals `max(1, floor(population * effectiveMorale / 10000))`; editor `soldierPopulationScale` scales `weighted` before applying `soldierMinimum`.)*
3. **8-Bit Sum Wrap & `200` Reserve Cap**:
   ```text
   calculatedSoldiers = sum(townSoldiers) & 0xFF                     # u8 return wraps modulo 256!
   admitted           = min(calculatedSoldiers, 200 - u8[0x80190F80])
   u8[0x80190F80]    += admitted                                     # Soldier Reserve (max 200)
   u8[0x80190F81]     = (u8[0x80190F81] + admitted) & 0xFF           # companion Soldier counter
   ```

## Victory Predicate Ordering (`stage_is_boss_defeated` & `game/scenarios/mission-victory.c`)

`func_001390f0` only triggers when the scenario's victory check passes (`ESET` header byte `9`, `1` in all 63 retail files -> `stage_is_boss_defeated` testing boss slot `0x1E` active bit `0x10` clear, plus `0x1F` on keys `45`/`46`, or captured-site `0x0002` on key `8`). For custom authored scenarios with **zero enemy squads**, the editor installs `game/scenarios/mission-victory.c` so liberating the declared `objective: true` stronghold wins the mission!

## Modder reference

### Structured CLI & Editor Operations
- **Edit Goth divisors, Soldier scaling/minimum, and mission-clear Reserve XP**:
  - `{"op": "rules"}`
  - `{"op": "rules.set", "gameRules": {"gothLowDivisor": 25, "gothHighDivisor": 50, "soldierPopulationScale": 100, "soldierMinimum": 1, "reserveXp": 20}}` (compiles `game/tools/goth-settlement.c` & `reserve-xp.s`).
- **Edit stronghold `population`, `morale`, and `objective` victory site**:
  - `{"op": "world.towns", "ids": [43, 44, 48]}`
  - `{"op": "world.town.set", "id": 48, "population": 850, "morale": 65, "objective": true}`
- **Edit initial `allied` / `enemy` / `neutral` strongholds per scenario**:
  - `{"op": "world.scenario.set", "key": 1, "siteAllegiance": {"row": 0, "allegiance": "allied"}}`
- **Edit per-scenario `baseGoth` (`z64 0x0013C55A + 12 * key`)**:
  - Inspect via `{"op": "bytes", "offset": "0x13C550", "size": 24}` and patch if needed, or adjust `gothLowDivisor` / `gothHighDivisor` / town `population`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Scenario RAM | Role |
|---|---|---:|---:|---|
| `func_001390f0` | `game/accepted/library/src/lib/func_001390f0.c` | `0x001390F0` | `0x801E49B0` | Master scenario-clear settlement (Goth, Soldiers, boss drops, `state = 0x1B`) |
| `goth-settlement.c` | `game/tools/goth-settlement.c` | `0x001390F0` | `0x801E49B0` | Editor C adaptation of `func_001390f0` (`gothLowDivisor`, `gothHighDivisor`, `reserveXp`) |
| `stage_site_sum_liberated_base` | `game/accepted/library/src/overlays/descriptor_07/stage_site_sum_liberated_base.c` | `0x00127BFC` | `0x801D34BC` | Sums `population (+0x20)` across sites with `flags & 0x0002` |
| `stage_site_calc_bonus_soldiers` | *(ASM / patched by `game-rules.json`)* | `0x00127C50` | `0x801D3510` | Per-site Soldier calculator (`soldierPopulationScale`, `soldierMinimum`) |
| `stage_is_boss_defeated` | *(ASM / `game/scenarios/mission-victory.c`)* | `0x00139C10` | `0x801E54D0` | Mission-completion victory gate |

### Verification & Edge Cases
- **`u8` Modulo-256 Wrap on Soldier Sum**: `stage_site_calc_bonus_soldiers` returns `u8`, so if modded `population` or `soldierPopulationScale` pushes a single mission's Soldier sum to `>= 256`, the award wraps (`256 -> 0` Soldiers!). Keep total mission Soldier yield `< 255`.
- **Starting Allied Strongholds Count**: Because `stage_site_sum_liberated_base` and `stage_site_calc_bonus_soldiers` test `flags & 0x0002` at mission clear, strongholds set to `"allied"` in `world.scenario.set` automatically pay Goth population and Soldiers unless captured by the enemy.
