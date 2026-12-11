[Game systems index](game-systems.md)

# Unity and combined spells

Technical reference for squad Unity storage/lifecycle, 2- and 3-caster Combined Spell synthesis (`func_0022F580`), prefix-trie recipe resolution, and Soldier multi-group physical Charge (`func_00230A9C`) in *Ogre Battle 64* (US Rev 0).

## Two Distinct Multi-Actor Systems (`battle_build_command_stream`)

For each 3-actor column bucket built by `battle_build_row_action_order` (`positions 0..2`, `3/6`, `4/7`, `5/8`), `battle_build_command_stream` tries two group resolvers in order:

1. **Physical Soldier Multi-Group Charge (`func_00230A9C`)**: Tested **first**. Requires `2` or `3` Soldier groups (`secondary_class == 1`). **Does NOT read or roll against squad Unity.**
2. **Combined Spell Resolver (`func_0022F580`)**: Tested **only if `func_00230A9C` returns `0`**. Gates on squad Unity (`saved +0x0C`), then resolves 2- or 3-caster spell combinations through three ROM tries.

**Shared Tactic Suppression (`func_0020D814 == 1`)**: Both `func_00230A9C` and `func_0022F580` immediately return `0` when the acting squad's current tactic is **`1` (`Attack Strongest`)**. Only `Autonomous` (`0`), `Attack Leader` (`2`), and `Attack Weakest` (`3`) permit Charge or Combined Spells.

## Squad Unity Field & Lifecycle (`saved +0x0C` / `active +0x1F`)

Unity has **one** gameplay consumer in the entire ROM: the initial activation roll of `func_0022F580`. It does not affect damage, accuracy, spell tier, movement, morale, or Soldier Charge.

| Representation / Event | Location & Width | Exact Rule & Owner |
|---|---|---|
| **Persistent squad table** | `0x801971F0 + squadIdx * 25 + 0x0C` (`u8`; 7-bit `0..127` in battery save) | Read directly by `func_0022F580` in battle (`squadIdx` from `0x801976DC` player or `0x801976E8` opponent). |
| **Active Army squad copy** | `*(0x80196AF8) + 0x117C + slot * 0x36 + 0x1F` (`u8`) | Copied in by `army_org_unpack_workspace` and written back by `func_000C1D68`. |
| **Battle win progression** | `newUnity = min(oldUnity + 5, 99)` | `battle_set_result_phase` (`z64 0x00215710..0x0021577C`) when `result +0x6068 == 0` and `playerSquad < 30`. |
| **Flag of Unity (`consumable 20` / `0x14`)** | `newUnity = min(oldUnity + (PRNG() % 5) + 1, 100)` | `func_000c9850` (`z64 0x000CA35C..0x000CA3A4`). |
| **Non-player template init** | `0x50` (`80`) | `func_00105CC0` initializes non-player unit records `32..48` from templates at `z64 0x0013CCC0`. |
| **Army composition resets** | Resets to `0` on ordinary nonleader reserve removal/placement (`func_000B7C7C`) | **Retained** on direct inter-squad move/swap (`func_000B7978`), leader change (`func_000B7910`), and Soldier group create/disband (`func_000B8160` / `func_000B7EA4`). |

## Combined Spell Gate & Eligibility (`func_0022F580`)

1. **Unity Threshold Roll (`z64 0x0022F60C..0x0022F670`)**:
   ```text
   roll = func_00022e60() % 100      # 0..99
   pass = (roll <= squadUnity)       # Unity 0 -> 1% (roll 0); Unity 99 or 100 -> 100%
   ```
2. **Actor & Action Eligibility**:
   - At least `2` of the `3` bucket actors must be alive, not petrified (`0x02`), not asleep (`0x04`), not paralyzed (`0x08`), on the current action pass (`actions_used == field00`), and have `actions_used < action_limit`.
   - Resolved row action (`actor +0x7C`, set by `func_0022EF50`) must be magic category `3` with `D1 < 7` (excludes Drakonite `99..102` and Blast/Summon templates) and compact category `1` (`T1`), `3` (`T2`), or `5` (`T3`).
   - **Shared Target Gate**: At least `2` eligible casters must select the **exact same target actor** (`actor +0x68`). Switching tactic to `Attack Leader` (`2`) forces casters onto one target.

### The 17 Eligible Input Spells

| Element | `T1` (cat `1`) | `T2` (cat `3`) | `T3` (cat `5`) |
|---|---|---|---|
| **Wind (`1`)** | `55` Lightning | `57` Thunder Flare | `59` Shock Bolt |
| **Flame (`2`)** | `63` Fireball | `65` Fire Storm | `67` Ray of Paralysis |
| **Earth (`3`)** | `71` Acid Vapor | `73` Crag Press | `75` Poison Cloud |
| **Water (`4`)** | `79` Ice Blast | `81` Ice Field | `83` Slumber Mist |
| **Virtue (`5`)** | `87` Healing | `89` Healing Plus | *(template 47 resolves to `87` Healing)* |
| **Bane (`6`)** | `91` Word of Pain | `93` Dark Quest | `95` Nightmare |

*(Auto-T2 actions `49` Evocation and `50` Ninja Art resolve to one of `57, 65, 73, 81, 93` before the reducer runs, so Ninja Master / Sphinx / Baldwin can combine!)*

## Prefix-Trie Recipe Tables (`func_002397D4` & `z64 0x008AC4C6..0x008ACB2E`)

`func_002397D4` filters and maps 2 or 3 candidate casters using three ROM tries (`0x008AC4C6` element selector, `0x008AC5F6` category selector, `0x008AC656` output recipe trie):

### Two-Caster Recipes (`48` total)
- **Same-Element (`18` pairs, `T1`/`T2` only — `T3 + T3` never combines)**:
  - `T1 + T1 ->` combined T1 (`56` Lightning, `64` Fireball, `72` Acid Vapor, `80` Ice Blast, `88` Healing *(adds ailment cure!)*, `92` Word of Pain).
  - `T1 + T2 ->` single-ID T2 (`57, 65, 73, 81, 90` Healing Plus *(adds ailment cure!)*, `93`).
  - `T2 + T2 ->` combined T2 (`58` Thunder Flare, `66` Fire Storm, `74` Crag Press, `82` Ice Field, `90` Healing Plus, `94` Dark Quest).
- **Cross-Element (`30` pairs across 6 families — Wind+Earth, Flame+Water, Virtue+any, Earth+Bane, and Water+Bane do NOT combine)**:

| Element Pair | `A1 + B1` (Low) | `A1 + B2` or `A2 + B1` (Mid) | `A2 + B2` (High) | `A3 + B3` (Status T3) |
|---|---|---|---|---|
| **Wind + Flame** | `111` Plasma Ball | `112` Plasma Storm | `113` Plasma Storm | `115` Bind Flare |
| **Wind + Water** | `104` Ionosphere | `105` Atmosphere | `106` Atmosphere | `108` Deep Sleep |
| **Flame + Earth** | `118` Lava Shot | `119` Lava Flow | `120` Lava Flow | `122` Poison Plant |
| **Earth + Water** | `125` Clay Assault | `126` Blue Spiral | `127` Blue Spiral | `129` Poison Lime |
| **Wind + Bane** | `132` Infest | `133` Inferno | `134` Inferno | `136` Black Breeze |
| **Flame + Bane** | `139` Dark Blaze | `140` Dark Flame | `141` Dark Flame | `143` Doom |

### Three-Caster Selection, Recipes (`108` triples), Fallback (`528` pairs), and Retail Power Bug
- **Category Filter (`0x008AC5F6`)**: Keeps all 3 for `(T1/T2)^3` or `T3+T3+T3`; drops the lone `T3` from `(T1/T2)+(T1/T2)+T3` (2-caster fallback); drops the lone `T1/T2` from `(T1/T2)+T3+T3` (2-caster fallback).
- **Element Filter (`0x008AC4C6`)**: Keeps all 3 if same element or one of the 6 cross-element pairs above; if 2+1 incompatible elements, keeps the duplicated element pair; if 3 distinct elements, reduces to a deterministic pair (`W+F+E -> F+E`, `W+F+Wa/V/B -> W+F`, `W+E+Wa -> W+Wa`, `W+E+B -> W+B`, `W+E+V -> reject`, etc.). Unselected 3rd caster acts solo afterward!
- **All-Three Outputs**: `24` same-element `(T1/T2)^3`, `72` cross-element `(T1/T2)^3` (`Low`: `A1+A1+B1`/`A1+B1+B1`; `Mid`: one `T2`; `High`: two or three `T2`s, with `71+79+81 -> 127` exception), and `12` cross-element `T3` triples (`A3+A3+B3` / `A3+B3+B3 -> 116, 109, 123, 130, 137, 144`).
- **Retail 3-Caster Power Bug (`func_0022F580`)**: 2-caster spells average caster offense `A` and multiply by `1.5×`. In the 3-caster branch of retail `func_0022F580`, the code multiplies `actions_used` instead of the averaged offense sum before `battle_compute_attack_amount`, collapsing 3-caster `A` to near zero (clamped to `baseDiff = 1`). Fixable via C adaptation of `game/attacks/attack-combined.c`!

## Soldier Multi-Group Charge (`func_00230A9C`)

Accepted pure-C `func_00230A9C` (z64 `0x00230A9C`, Battle RAM `0x801ED7CC`):
1. Selects `2` or `3` living, unpetrified, awake, unparalyzed **Soldier** groups (`secondary_class == 1`) in the bucket whose `func_00233ED4` target matches, provided `tactic != 1` (`Attack Strongest`).
2. Rolls one outer hit check `func_002365BC(selected[0], target, ...)`.
3. On hit, loops over each participating Soldier group (`i = 0..selectedCount-1`) and each living sub-member (`primary_children[0..2] != NULL`, up to `9` Soldiers), incrementing `hitCount` whenever `func_00022e60() % 100 < innerH`.
4. Multiplies `battle_compute_physical_attack_power(selected[0], target)` by `D_801F68D0[hitCount]` (z64 `0x00239BA0`, RAM `0x801F68D0`):
   - `hitCount 0..9` multipliers: **`[0.0, 0.6, 0.8, 1.0, 1.3, 1.6, 2.0, 2.3, 2.6, 3.0]`** (`3` hits = `1.0×`, `6` hits = `2.0×`, `9` hits = `3.0×`), then passes through `battle_compute_attack_amount`!

## Modder reference

### Structured CLI & Editor Operations
- **Combined spell output stats, elements & animations**: `{"op": "attacks", "ids": [56, 88, 104, 111, 118, 125, 132, 139]}` and `{"op": "attack.set", "id": 113, "powerPercent": 150, "calculation": 7}`.
- **Flag of Unity gain**: `{"op": "consumables.effects", "ids": [20]}` / `{"op": "consumable.effect.set", "id": 20, "tree": ...}` (adapted via `game/consumables/tree-func_000c9850.c`).
- **Patching Unity roll, recipes, or 3-caster bug**: Extract sources (`--extract-sources`) or patch `func_0022F580` (`game/attacks/attack-combined.c`) / `func_00230A9C` via `patch.check` + `patch.put`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Battle RAM | Role |
|---|---|---:|---:|---|
| `func_0022F580` | `game/accepted/library/src/battle/func_0022F580.c` | `0x0022F580` | `0x801EC2B0` | Combined-spell Unity gate, target match, trie call, synthesis & damage |
| `attack-combined.c` | `game/attacks/attack-combined.c` | relocated | relocated | Editor adaptation of `func_0022F580` for custom attack/stream rules |
| `func_00230A9C` | `game/accepted/library/src/battle/func_00230A9C.c` | `0x00230A9C` | `0x801ED7CC` | Soldier 2/3-group Charge (`secondary_class == 1`, `D_801F68D0` `0.0..3.0×`) |
| `func_0020D814` | `game/accepted/library/src/overlays/descriptor_10/func_0020D814.c` | `0x0020D814` | `0x801CA384` | Reads active tactic (`== 1` `Attack Strongest` aborts Charge & Combined Spells) |
| `battle_evaluate_combined_attack_amounts` | `game/accepted/library/src/lib/battle_evaluate_combined_attack_amounts.c` | `0x00239338` | `0x801F6068` | Prefix-trie walker helper |
| `func_002397D4` | *(ASM / trie driver)* | `0x002397D4` | `0x801F6504` | Evaluates `0x008AC4C6` / `0x008AC5F6` / `0x008AC656` recipe tries |
| `func_00210730` / `079C` / `0820` | `game/accepted/library/src/overlays/descriptor_10/func_00210730.c`.. | `0x00210730`.. | `0x801CD2A0`.. | Element, output, and category trie traversal wrappers |

### Verification & Edge Cases
- **Combined Virtue Healing (`88` / `90`) vs Solo Healing (`87` / `89`)**: Only the combined action IDs `88` and `90` carry secondary `status: 11` (`Remove ailments`); editing `87` or `89` does not modify combined Healing, and vice versa.
- **Unity `0` Still Fires `1%` of the Time**: Because `func_0022F580` rejects only when `threshold < roll` (`0..99`), `threshold == 0` still passes on `roll == 0`. To disable combined spells completely for Unity `0`, guard `threshold == 0` explicitly.
