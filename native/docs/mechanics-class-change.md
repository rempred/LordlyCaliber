[Game systems index](game-systems.md)

# Changing class

Technical reference for manual Army class-change eligibility (`func_000BEDB8`), the class-line/family table (`0x000DBD2C`), LZSS stat/Alignment gates (`OBSG`), standard-equipment purchasing, Centurion/Lich/Vampire/Princess special rules, and `promotions` CLI operations in *Ogre Battle 64* (US Rev 0).

## Manual Class-Change Architecture

Manual class changes in the Army menu read **three separate data structures** (never `class B53..B56`, which only control level-1..N stat initialization history in `class_resolve_history_at_level`):

1. **Class-Line Table (`z64 0x000DBD2C`, Army RAM `0x801EF2CC`, 81 × 2-byte rows for `0x00..0x50`, `FF FF` terminator)**:
   - `byte 0 & 0x0F`: `familyId` (`0` None, `1` Male, `2` Female, `3` Angels, `4` Undead, `5` Hawkmen, `6` Dragons, `7` Wyrms, `8` Griffins, `9` Hellhounds, `10` Golems; extended by editor `game/promotion/family-lookup.c`).
   - `byte 0 & 0x80`: `equipmentSetListed` (`1` = appears in shop/Army `Buy Standard Equipment` list via `army_org_build_purchasable_class_list`).
   - `byte 1`: `compatibilityMask` (`0x01` Male, `0x02` Female, `0x04` Angels/Undead, `0x08` Hawkmen, `0x10` Beasts/Dragons, `0x20` Golems; Lich `0x26` has `00 03` matching both Male and Female).
2. **Stat-Gate Table (`z64 0x023CDECE` LZSS resource, 81 × 8-byte rows = `648` bytes; relocated up to `659B` logical stream at `0x027B0800` `OBSG`)**:
   - Bytes `0..5`: Minimum `STR`, `VIT`, `INT`, `MEN`, `AGI`, `DEX` (`0` or `0xFF` = no requirement; tested against **bare permanent** character stats `+0x1C..+0x26`, excluding equipment!).
   - Bytes `6..7`: Inclusive `[alignmentMin, alignmentMax]` (`0..100`).
   - **No level or Luck gate exists** in manual class changes.
3. **Discovered-Class Bitset (`RAM 0x80196A76`)**: Refreshed on Army menu entry by `func_000C3DAC` -> `func_000C3900`; hides undiscovered target classes until held in roster or unlocked by compatibility/stat discovery.

## Menu List & Eligibility Predicate (`army_org_build_class_change_list` & `func_000BEDB8`)

### Candidate List (`army_org_build_class_change_list` / adapted `game/promotion/family-menu.c`)
- Resolves effective current class: `secondary_class` (`+0x12`), or the named-character alias map (`z64 0x000DBE18`) when `class[primary].B57 == secondary`.
- `familyId == 0`: Lists only the current class (disabled).
- Retail playable manual families are **`1` (Male)**, **`2` (Female)**, and **`5` (Hawkmen)**:
  - Family `1` lists discovered family-`1` classes **plus Lich (`0x26`) and Vampire (`0x2B`)** (`behavior` `withLichAndVampire`).
  - Family `2` lists discovered family-`2` classes **plus Lich (`0x26`)** (`behavior` `withLich`).
  - Family `5` lists discovered family-`5` classes (`Hawkman` `0x28`, `Vultan` `0x29`, `Raven` `0x2A`; `behavior` `withinFamily`).
  - Retail families `3, 4, 6..10` list discovered same-family rows as **disabled** (`noManualChanges`) unless changed via `promotion.set`!

### Seven-Step Eligibility Check (`func_000BEDB8`, Army RAM `0x801D2358`)
1. **Compatibility (`func_000c37ec`)**: Source `mask` `1` or `2` requires `(srcMask & dstMask) != 0` and `srcFamily != 0`; source `mask` `8` requires `srcFamily == 5 && dstFamily == 5` (or custom `familyLinks` in editor).
2. **Stat & Alignment Gates**: Character bare `STR..DEX >= gate[0..5]` and `alignmentMin <= character.alignment <= alignmentMax`.
3. **Standard Equipment Availability & Special-Item Gate**: Checks the target class's 4 default items (`class B34, B36, B38, B40`):
   - Passes for free if already worn by the character or `inUse < totalOwned` in `0x80196B00`.
   - If no spare is owned and `item.B22 & 0x80` is set (**unpurchasable unique/catalyst gear**, fail reason `3`), promotion is **refused**! This is what gates special classes in retail:
     - **Princess (`0x21`)**: Default head item **Dream Tiara (`0x00EA`)** has `B22 & 0x80`!
     - **Lich (`0x26`)**: Default accessory **Ring of the Dead (`0x0105`)** has `B22 & 0x80`!
     - **Vampire (`0x2B`)**: Default armor **Bloody Coat (`0x00CE`)** and accessory **Silvrleen (`0x0106`)** have `B22 & 0x80`!
     - **Sword Master (`0x16`) / Dragoon (`0x14`) / Enchanter (`0x19`) / Diana (`0x1C`) / Dragon Master (`0x1D`) / Priest (`0x20`)**: Require spares of non-shop swords/spears/dolls/bows/helms/vestments if `B22 & 0x80` is set; standard shop-buyable defaults are auto-purchased!
4. **Task Guard**: Auto-purchasing missing standard gear fails during task type `3` (reason `5`).
5. **Goth Cost (`army_org_calc_class_change_equipment_cost`)**: Sums `item.price` across missing purchasable standard items; must be `<= Goth` (`0x80196A6C`, reason `4`).
6. **Centurion Gate (`0x22` Male / `0x23` Female)**: Requires persistent story **flag `3`** set **AND** character graduation counter **`+0x36 == 99`** (5 Soldier graduations × `+20` capped at `99`, reason `2`).

## Commit Side Effects (`func_000CDDF0`)

When confirmed:
1. Subtracts auto-purchase Goth cost (`army_org_calc_class_change_equipment_cost`) and increments `totalOwned` for bought standard items.
2. Unequips the character's 4 previous items (`+0x2A..+0x30` cleared to `0x0000` so target class defaults take over).
3. Updates class bytes: if `class[primary].B57 != 0` (named/special character like Magnus, Dio, Katreda, Asnabel, Troi, Liedel, Sheen, Meredia, Paul, Carth), **retains `primary_class` (`+0x11`)** (preserving unique portrait/name/identity) and writes `targetClass` to **`secondary_class` (`+0x12`)**; if `B57 == 0` (generic unit), writes `targetClass` to **both `+0x11` and `+0x12`**.
4. **Preserves** `HP`, `STR..DEX`, `Luck`, `Alignment`, `Element (+0x1A)`, `Level`, `XP`, and counters (`+0x36/+0x37`); recomputes squad movement (`army_org_get_squad_movement_type`), carry capacity (`army_org_update_squad_item_capacity`), and formation size.

*(Note: Consumable transformation items like Lycanthrope's **Mirror of Illusion** or **Crown of Vixen** execute through the consumable effect dispatcher `func_00041098` / `func_000c9850`, not `func_000BEDB8`; see [mechanics-items.md](mechanics-items.md).)*

## Modder reference

### Structured CLI & Editor Operations
- **Inspect promotion families, masks, and stat/Alignment gates**:
  - `{"op": "promotions", "ids": [5, 6, 19, 33, 34], "includeFamilies": true}`
- **Edit class gates, promotability, family & equipment-set listing**:
  - `{"op": "promotion.set", "classId": 6, "promotable": true, "familyId": 1, "compatibilityMask": 1, "equipmentSetListed": true, "gates": {"str": 70, "vit": 65, "alignmentMin": 0, "alignmentMax": 65}}`
- **Create custom promotion families or cross-family links**:
  - `{"op": "promotion.set", "createFamily": {"name": "Constructs", "rules": "withinFamily"}}` (`rules`: `"withinFamily"`, `"withLich"`, `"withLichAndVampire"`, `"noManualChanges"`).
  - `{"op": "promotion.set", "familyLinks": {"familyId": 1, "links": [16]}}` (`links` takes promotion **family IDs** — `1..15` retail or `16+` from `createFamily`, not class IDs; compiles `game/promotion/family-menu.c` & `family-lookup.c`).
- **Edit catalyst / standard gear requirements**:
  - Change target class `equipment0..3` via `{"op": "set", "table": "classes", "ids": [33], "values": {"equipment3": 234}}` or toggle item auto-buy restriction bit `0x80` in `items.b22Raw` (`{"op": "set", "table": "items", "ids": [234], "values": {"b22Raw": 0}}`).

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Army RAM | Role |
|---|---|---:|---:|---|
| `func_000bbd50` / `func_000bbd80` | `game/accepted/func_000bbd50.c`, `game/promotion/family-lookup.c`, `compatibility-mask.c` | `0x000BBD50`, `0x000BBD80` | `0x801CF2F0`, `0x801CF320` | Class-line `familyId` and `compatibilityMask` getters |
| `func_000c37ec` | `game/accepted/library/src/lib/func_000c37ec.c` | `0x000C37EC` | `0x801D6D8C` | Source-to-target family & bitmask compatibility predicate |
| `army_org_build_class_change_list` | `game/accepted/library/src/lib/army_org_build_class_change_list.c`, `game/promotion/family-menu.c` | `0x000BF248` | `0x801D27E8` | Builds filtered target-class list for class-change menu |
| `army_org_count_class_change_availability` / `army_org_build_purchasable_class_list` | `game/accepted/library/src/lib/army_org_count_class_change_availability.c`, `army_org_build_purchasable_class_list.c`, `game/promotion/equipment-class-menu.c` | `0x000BF458`, `0x000BF5DC` | `0x801D29F8`, `0x801D2B7C` | Standard-equipment list builder (`byte0 & 0x80`) |
| `army_org_calc_class_change_equipment_cost` | `game/accepted/library/src/lib/army_org_calc_class_change_equipment_cost.c` | `0x000BF9C8` | `0x801D2F68` | Missing standard-equipment Goth price calculator |
| `func_000d0150` | `game/accepted/library/src/lib/func_000d0150.c`, `game/promotion/class-screen.c` | `0x000D0150` | `0x801E36F0` | Class-change screen setup & family behavior flags |
| `func_000BEDB8` | *(ASM only)* | `0x000BEDB8` | `0x801D2358` | Master 7-step class-change eligibility check |
| `func_000CDDF0` | *(ASM only)* | `0x000CDDF0` | `0x801E1390` | Class-change commit, Goth deduction, `B57` class write, gear swap |
| `class-discovery.c` / `category-*.c` | `game/promotion/class-discovery.c`, `category-tabs.c`, `category-class-counts.c` | relocated | relocated | Expanded roster discovery & `List Classes` category tabs |

### Verification & Edge Cases
- **Never Patch Stat Gates at Observed Heap Addresses (`0x80237C10` / `0x80231DC0`)**: The 648-byte stat-gate table is dynamically heap-allocated from LZSS ROM (`0x023CDECE` or relocated `OBSG` at `0x027B0800`); always use `promotion.set`!
- **`B53..B56` (`baseClass` / `intermediateClass`) Do NOT Unlock Promotions**: Editing `baseClass` only changes back-calculated stats for newly generated characters (`character_init_stats_to_level`); use `promotion.set` for menu eligibility.
