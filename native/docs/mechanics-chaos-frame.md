[Game systems index](game-systems.md)

# Chaos Frame

Technical reference for the global Chaos Frame byte (`0x801936A9`), stronghold takeover arithmetic (`func_0012FBB8`), Morale bit-7 capture penalties, enemy recapture losses (`stage_site_penalize_chaos_frame`), event-VM property `0xFF`, and ending/recruitment thresholds in *Ogre Battle 64* (US Rev 0).

## Storage & Complete Writer/Reader Census

- **Canonical RAM Address**: `0x801936A9` (`u8`, range `0..100`; inside mission header struct `0x801936A6 + 0x03`, persisted by the battery save codec).
- **Initialized to `50`** at New Game by `func_00042800` / `func_000428FC` (`z64 0x00042894`).
- **Combat Never Reads or Writes Chaos Frame**. Every write in the ROM belongs to one of five paths:
  1. New-game init (`func_00042800` -> `50`).
  2. Player stronghold takeover (`func_0010DDB4` -> `func_0012FBB8`: `-5..+2`).
  3. Enemy stronghold recapture (`func_001172B0` -> `stage_site_penalize_chaos_frame`: `-2` unless site Morale is `0xFF`).
  4. Resident event-script interpreter (`func_00046854`, property `0xFF`: clamped `±5/10/15/20`).
  5. Director bytecode command `0xB6` (`chaos_frame_adjust` clamp helper; unused in retail streams).

## Stronghold Takeover Formula (`func_0012FBB8`)

Accepted pure-C `func_0012FBB8` (z64 `0x0012FBB8..0x0012FDFB`, Scenario RAM `0x801DB478`) runs when player squad `unitIndex` (`0..29`) enters a non-allied stronghold `siteIndex` (`36`-byte runtime site record at `0x801951B0 + siteIndex * 36`):

1. **Morale `0xFF` Early Exit**: Reads `siteMoraleRaw = u8[0x801951CE + siteIndex * 36]` (copied unchanged from `ktenmain` byte `24` by `func_00127830`). If `siteMoraleRaw == 0xFF` (e.g., Winnea gardens, Castle Talpaea parks, neutral Volmus Mine), **returns immediately with `0` Chaos Frame change**.
2. **Squad Mean Alignment**: Averages `character[id].alignment` (`+0x1B`) over valid ordinary member IDs `1..98` in `0x801971F2 + unitIndex * 25` (Soldiers `100..219` are excluded; if `validCount == 0`, uses **`50`**):
   ```text
   unitAlign = floor(sum(member.+0x1B) / validCount)
   score     = abs(unitAlign - (siteMoraleRaw & 0x7F))
             + (40 if (siteMoraleRaw & 0x80) != 0 else 0)
             + (rand() % 8)                                  # 0..7 jitter
   ```
3. **Score-to-Delta Lookup & Message Switch**:

| `score` Range | `0..5` | `6..15` | `16..30` | `31..50` | `51..80` | `81..110` | `111..140` | `141+` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **Chaos Frame `delta`** | **`+2`** | **`+1`** | **`0`** | **`-1`** | **`-2`** | **`-3`** | **`-4`** | **`-5`** |

`ChaosFrame = clamp(ChaosFrame + delta, 0, 100)`. `func_0012FBB8` returns `(score >= 31)`: for enemy-held sites, `func_0010DDB4` displays `"liberated"` when `score <= 30` and switches to `"captured"` when `score >= 31` (neutral towns always display `"captured"` regardless of score).

### Critical Rule: `takeoverPenalty` (Morale Bit 7) != Neutral Allegiance!
- The `+40` penalty comes **solely** from `siteMoraleRaw & 0x80` (`world.towns.takeoverPenalty`), **not** from `SCINCSV` neutral allegiance!
- In retail missions: **15 neutral towns** (`22` appearances from mission #14 onward, e.g., Chig Nik `40`, Kynora `25`, Tananna `41`, Amdelm `87`, Sheesaku `50`, Raguza `47`, Gaeta `49`) have **bit 7 clear** and **raise Chaos Frame (`+1` or `+2`)** when entered by a matching-Alignment squad, even though the popup says `"captured"`!
- Conversely, **4 enemy-held strongholds** (Laguat key `5`, Idorf key `12`, Billney keys `10`/`22`) have **bit 7 set** (`+40` penalty), and bit 7 persists in `+0x1E` across every recapture!
- **Enemy Recapture (`stage_site_penalize_chaos_frame`)**: Whenever an enemy squad retakes a player-held site (`+0x1C` `0x0002 -> 0x0004`) whose `siteMoraleRaw != 0xFF`, Chaos Frame drops by **`-2`** (regardless of Alignment or Morale value).

## Event Scripts, Recruitment Gates, and Endings (`func_00046854`)

In the 115-row event directory (`0x003A5668`, interpreted by `func_00046854`), Chaos Frame is **property `0xFF`**:

| Consumer / Story Check | Exact Retail Condition on `0x801936A9` (`CF`) | Event Row / Mechanism |
|---|---|---|
| **Liedel** recruitment | `CF >= 34` (`CF > 33`) | Event script property `0xFF` read |
| **Sheen** recruitment scene | `CF <= 67` (`CF < 68`) | Row `20` (older fan guides claiming `<= 60` are wrong) |
| **Valkyrie Debonair** | `CF >= 34` | Event script property `0xFF` read |
| **Destin & Gilbert** | `34 <= CF <= 67` -> Destin only; `CF >= 68` -> Destin + Gilbert | Row `37` |
| **Carth** recruitment | **No CF check** (`CF` ignored; requires living `0x7C` Black Knight, flag `202`, and flags `83,85,89,95,96` clear) | Row `43` |
| **Flaum** (Area Investigation) | `CF >= 50` (plus flags `55, 48, 51, 70`) | Row `105` |
| **Council / Ending Band Snapshot** | High `CF >= 68` (sets flag `162`/`170`), Mid `34..67` (sets flag `163`/`171`), Low `0..33`; Director `0xBE` computes `min(CF / 34, 2)` | Row `114` / Row `66` / Director `0xBE` |
| **Scenario Goth Settlement** | `(50 - CF) * pop / 25` (`CF < 50`) vs `(CF - 50) * pop / 50` (`CF >= 50`) | `func_001390F0` (read-only) |
| **Post-Credits Readout** | Displays final numeric `CF` | `func_001EB608` (overlay descriptor 15) |

## Modder reference

### Structured CLI & Editor Operations
- **Stronghold Morale (`0..100`, or `255` no-CF) & `+40` Takeover Penalty bit**:
  - `{"op": "world.towns", "ids": [43, 50]}`
  - `{"op": "world.town.set", "id": 50, "morale": 45, "takeoverPenalty": false}`
- **Initial Stronghold Allegiance (`allied` / `enemy` / `neutral`)**:
  - `{"op": "world.scenario", "key": 1}` / `{"op": "world.scenario.set", "key": 1, "siteAllegiance": {"row": 7, "allegiance": "neutral"}}`
- **Story Event Chaos Frame Reads & Grants (`property 0xFF`)**:
  - `{"op": "events", "row": 20}` / `{"op": "event.set", "trees": ...}` (see [scenario-events.md](scenario-events.md) and [dialogue-runtime.md](dialogue-runtime.md) for two-option `@w3001`/`@w3255` choice slots).
- **Army Screen Chaos Frame HUD Counter**:
  - `{"op": "rules.set", "chaosFrameCounter": true}` (installs `game/tools/chaos-task.c` & `chaos-module.s` to display live `0x801936A9` next to War Funds).

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `func_0012FBB8` | `game/accepted/library/src/lib/func_0012fbb8.c` | `0x0012FBB8` | `0x801DB478` | Player stronghold takeover CF score & delta (`-5..+2`) |
| `func_0010DDB4` | `game/accepted/library/src/lib/func_0010ddb4.c` | `0x0010DDB4` | `0x801B9674` | Site entry handler calling `func_0012FBB8` & setting flag `0x0002` |
| `stage_site_penalize_chaos_frame` | `game/accepted/library/src/overlays/descriptor_07/stage_site_penalize_chaos_frame.c` | `0x0012FDFC` | `0x801DB6BC` | Enemy recapture `-2` CF penalty (`siteMoraleRaw != 0xFF`) |
| `func_00046854` | `game/accepted/library/src/lib/func_00046854.c` | `0x00046854` | `0x80170954` | Event-script VM (`property 0xFF` reads at `0x470EC`, writes at `0x47360`) |
| `chaos_frame_adjust` | `game/accepted/library/src/lib/chaos_frame_adjust.c` | `0x00045CB0` | `0x8016FDB0` | Director `0xB6` CF clamp helper |
| `func_00042800` | `game/accepted/library/src/lib/func_00042800.c` | `0x00042800` | `0x8016C900` | New-game `ChaosFrame = 50` initializer |
| `chaos-task.c` | `game/tools/chaos-task.c`, `chaos-module.s` | relocated | relocated | Army Management live Chaos Frame counter (`chaosFrameCounter`) |

### Verification & Edge Cases
- **Council Snapshot Timing (Row `114`)**: Late-game council/ending variants read flags `162`/`163` (`170`/`171`) snapshotted after Temple of Berthe, **not** live `0x801936A9` alone; if testing ending scenes via savestate pokes, update both `0x801936A9` and those event flags (or test from before Row `114`).
- **Shared `ktenmain` Town Records**: Editing `morale` or `takeoverPenalty` on a `world.towns` ID affects every mission/Area Investigation that references that `ktenmain` stronghold row.
