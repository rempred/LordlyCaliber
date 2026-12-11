[Game systems index](game-systems.md)

# Items you use and carry

Technical reference for the 45-entry consumable/quest-item table (`0x000645CC`), two-phase item effect dispatch (`func_00041098` & `func_000c9850`), squad carried-supply capacity (`B59`), `ESET` initial supply presets (`func_00195D9C`), and map Fatigue/rest/clock cycles in *Ogre Battle 64* (US Rev 0).

## Consumable Master Table & Army Inventory

- **Master Table (`45` records × `12` bytes, `z64 0x000645CC`)**: Record `0` sentinel + IDs `1..44` (`price`, `flagHi`, `tier` target mode `1` character / `2` squad, `metadata` byte `+5` where `0` = squad-carriable).
- **Live Army Consumable List (`RAM 0x80193AC0`, `40 × 4`-byte records)**: `[u16BE itemId, u8 assignedCount, u8 totalOwned]`. Carried items remain included in `totalOwned`; `inventory_recount_equipped` recounts `assignedCount` across occupied player squads, and Army UI displays `available = totalOwned - assignedCount`.
- **Squad Carried-Item Slots (`saved +0x0D..+0x16` `u8[10]`, `active +0x22..+0x34` `u16[10]`)**:
  - **Squad Capacity**: `sum(class.B59)` (`classes.itemCapacity`, resolved via `B57` rule; Soldiers use `1/1` = `2` slots; regular humans `1..2`; max `10` per squad).
  - **Save Codec Width**: Regular battery saves pack each carried consumable ID in **5 bits (`0..31`)**; retail carriable IDs (`byte +5 == 0`) are **`1..20` and `24..31`**.

## Consumable Effect Dispatch (`func_00041098` & `func_000c9850`)

Accepted pure-C `func_00041098(apply_effect, effect_value, item_id, target_index)` (z64 `0x00041098`, Resident RAM `0x8016B198`) runs in two phases: `apply_effect == 0` rolls/queries the preview amount, and `apply_effect == 1` commits `effect_value` without re-rolling:

| ID(s) | Item Name(s) | Exact Retail Formula & Constraints |
|---:|---|---|
| `1`, `2`, `3` | Heal Leaf (`+100`), Heal Seed (`+300`), Heal Pack (`+150` all) | Ordinary characters (`< 100`): requires `hp != 0`, clamps to `max_hp`. Soldier groups (`>= 100`): **caps at `segments * floor(maxHP / 3)`** where `segments = ceil(currentHP / floor(maxHP / 3))` (cannot revive dead sub-members!). |
| `4`, `5` | Power Fruit (`-20`), Angel Fruit (`-50`) | Subtracts from ordinary character `fatigue` (`+0x32`), floored at `0` (no-op on Soldiers). |
| `6` | Revive Stone | Clears persistent Petrification bit `0x04` (`+0x33 & 0xFB`, or Soldier `0x80191010[id] & 0xFB`). |
| `7` | Altar of Resurrection | Restores `hp = max_hp` (works at `hp == 0`!) and clears Petrification (`+0x33 & 0xFB`). |
| `8` | Quit Gate | Scenario teleport to headquarters (`map_unit_squad_has_item`). |
| `9` | Champion Statuette | Resets `XP (+0x35) = 0` and calls `character_apply_level_up` (`+1` level, max `99`). |
| `10` | Cup of Life | Permanent `max_hp += (rand() % 6) + 5` (`+5..+10`, cap `999`). |
| `11..16` | Sword Emblem (`STR`), Bracer (`VIT`), Crown (`INT`), Mirror (`MEN`), Stone (`AGI`), Crystal (`DEX`) | Permanent `stat += (rand() % 3) + 2` (`+2..+4`, cap `999`). |
| `17`, `18` | Scroll of Discipline, Urn of Chaos | `alignment += (rand() % 3) + 1` (`+1..+3`, cap `100`) / `- ((rand() % 3) + 1)` (`-1..-3`, floor `0`). |
| `19` | Goblet of Destiny | Permanent `luck += (rand() % 3) + 1` (`+1..+3`, cap `100`). |
| `20` | Flag of Unity | `activeSquad.unity (+0x1F) = min(unity + (PRNG() % 5) + 1, 100)` (`func_000c9850`). |
| `21..23` | Silver Hourglass, Bell of Thunder, Cornucopia | Map/weather/time effects (`map_unit_squad_has_item`) / consumable tree handlers (`0x001A9290..`). |
| `24..31` | Passive carried items (`Medal of Vigor 24`, `Ansate Cross 25`, `Elem Pedra 26..28`, `Manual of Warfare 29`, `Mastaba's Barrier 30`, `Charge Horn 31`) | Checked passively in combat/results via `func_0020F9AC(itemId)` scanning `squad +0x0D..+0x16` (not consumed except Elem Pedra charges if scripted). |
| `32..44` | Transformation & quest items (e.g., Mirror of Illusion / Crown of Vixen / Love & Peace) | Handled in `func_000c9850` / `func_001A9290` / `func_001AD0E4` / `func_001AD8CC` (`game/consumables/tree-*.c`). |

## Scenario Enemy Supply Presets (`func_00195D9C`)

`ESET` Section 1 bytes `13..15` (`healing`, `fruit`, `revival` presets) populate a repeating 20-byte pattern, take the first `capacity` (`0..10`) slots (including empty padding slots in healing presets!), and sort nonzero IDs `1..6` ascending into `squad +0x0D..+0x16`:
- **Healing (`byte 13`)**: `0` none (`0` slots), `1` `[Leaf,0,0,0,0]` (`5`), `2` `[Leaf,Leaf,0,0]` (`4`), `3` `[Leaf,Leaf,Seed,0,0,0]` (`6`), `4` `[Seed,Seed,0,0]` (`4`), `5` `[Seed,Seed,Pack,0,0,0]` (`6`), `6` `[Pack,Pack,0,0]` (`4`).
- **Fruit (`byte 14`)**: `0` none, `1` `[Power,Power]`, `2` `[Power,Angel]`, `3` `[Angel,Angel]` *(never author `4` alone—emits 0 items and infinite-loops if `capacity > 0`!)*.
- **Revival (`byte 15`)**: `0` none, `1` `[Revive]`, `2` `[Revive,Revive]`.

## Marching Fatigue, Rest Healing, and Day/Night Clock

- **Marching Fatigue (`stage_unit_tick_rest_recovery` / `stage_unit_increment_fatigue` / `stage_unit_recover_fatigue_and_hp`)**: Advancing squads accumulate movement-cycle ticks (modified by terrain, Sky vs ground, night `18:00..06:00`, and `gameRules.fatigueRate`), incrementing non-Soldier members' `fatigue (+0x32)` up to `100` and auto-consuming carried Power/Angel Fruits or Heal items at AI/player thresholds (`stage_update_units_fatigue_and_recovery`).
- **Camp / Rest Recovery (`stage_unit_tick_fatigue` / `game/movement/cycles.c`)**: Resting squads run recovery cycles (accelerated at night, by **Healing Censer**, and by `gameRules.recoveryRate`), reducing Fatigue and restoring `gameRules.restHealing` HP (`retail = 1` HP per cycle, `0` disables HP rest healing) while keeping Soldier sub-member segment caps unless stationed in an allied stronghold.
- **Mission Clock (`calendar_step_stage_clock` / `game/tools/clock.c`)**: Controls `06:00..18:00` (`dayLength`) and `18:00..06:00` (`nightLength`) progression independently of unit march speed.

## Modder reference

### Structured CLI & Editor Operations
- **Consumable prices & target/carry metadata**:
  - `{"op": "records", "table": "consumables", "ids": [1, 4, 20, 29]}`
  - `{"op": "set", "table": "consumables", "ids": [1], "values": {"price": 50}}`
- **Consumable effect magnitudes & custom forward-branch trees**:
  - `{"op": "consumables.effects", "ids": [1, 4, 10], "includeCatalog": true}`
  - `{"op": "consumable.effect.set", "id": 1, "model": {"kind": "healHp", "amount": 150}, "updateHealingDescription": true}` (compiles `game/consumables/effects.c` & `tree.c`).
- **Class carried-item slot contribution (`B59`)**:
  - `{"op": "set", "table": "classes", "ids": [2], "values": {"itemCapacity": 2}}` *(keep squad 5-member max sum `<= 10` for `ESET` squads!)*.
- **Clock, Fatigue buildup, and Rest recovery rules**:
  - `{"op": "rules.set", "gameRules": {"dayLength": 100, "nightLength": 100, "fatigueRate": 100, "recoveryRate": 100, "restHealing": 1}}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `func_00041098` | `game/accepted/library/src/lib/func_00041098.c`, `game/consumables/effects.c` | `0x00041098` | `0x8016B198` | Core 2-phase consumable preview & application (`IDs 1..19`) |
| `func_000c9850` | `game/accepted/library/src/lib/func_000c9850.c`, `game/consumables/tree-func_000c9850.c` | `0x000C9850` | `0x801DCEB0` | Army item-use handler (including Flag of Unity `0x14` & class items) |
| `func_00195D9C` | `game/accepted/library/src/lib/func_00195D9C.c` | `0x00195D9C` | scenario | `ESET` supply-preset expander & sorter |
| `map_unit_squad_has_item` | `game/accepted/library/src/lib/map_unit_squad_has_item.c` | `0x00131480` | `0x801DCD40` | Scenario map field-item dispatcher (Quit Gate, Hourglass, Bell) |
| `stage_update_units_fatigue_and_recovery` / `3700` / `3A8C` / `3BE0` | `game/accepted/library/src/overlays/descriptor_07/stage_update_units_fatigue_and_recovery.c`..`3BE0.c` | `0x00133234`.. | `0x801DEAF4`.. | Auto-supply use, marching Fatigue cycle, and rest recovery helpers |
| `movement/cycles.c` & `tools/clock.c` | `game/movement/cycles.c`, `game/tools/clock.c` | relocated / `0x0004271C` | relocated / `0x8016C81C` | Editable Fatigue/rest cycle rates and day/night clock pacing |

### Verification & Edge Cases
- **5-Bit Battery Save Ceiling on Carried IDs**: Never make consumable IDs `>= 32` squad-carriable (`metadata == 0`) without expanding the battery-save codec—retail save packing truncates carried slot IDs to `5` bits (`0..31`).
- **`ESET` Capacity Overflow (`> 10`)**: If a 5-member `ESET` squad's `sum(class.B59)` exceeds `10`, `func_00195D9C` writes past `squad +0x16` into `tactic (+0x17)`! Keep `class.itemCapacity <= 2` on classes used in 5-member enemy templates.
