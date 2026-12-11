[Game systems index](game-systems.md)

# Equipment

Technical reference for the 278-entry equipment table (`0x00062310`), 4-slot equip compatibility (`func_000431a8` / `army_org_get_character_equipment`), fixed class equipment (`B42`), stat/resistance/combat-Luck/flag bytes, and custom weapon types (`domain.set` `"weaponTypes"`) in *Ogre Battle 64* (US Rev 0).

## Equipment Master Table & Inventory Storage

- **ROM & RAM Table (`278` logical records × `32` bytes)**:
  - Index `0` is the `0xFF`-filled sentinel; indices `1..277` (`0x0001..0x0115`) are named equipment items (`0x00FF` = `255` is **Firecrest**, NOT a sentinel!).
  - Stat-framed `B0..B27` start at `z64 0x00062310 + itemId * 32` (`Resident RAM 0x8018C410 + itemId * 32`); each record's 4-byte name pointer (`logical B28..B31`) sits physically at `statOff - 4..-1`.
- **Character Overrides (`u16BE × 4` at `+0x2A, +0x2C, +0x2E, +0x30`)**:
  - Slot order: **`0` Weapon (`+0x2A`)**, **`1` Body (`+0x2C`)**, **`2` Off-hand (`+0x2E`)**, **`3` Head / Accessory (`+0x30`)** (accessories can also occupy other compatible slots per `army_org_get_character_equipment`).
  - Value `0x0000` resolves dynamically to the character's class default (`class B34, B36, B38, B40` `u16BE`, via `B57` class-copy getters `func_00043208`..`func_00043358`). Always read/write full `16-bit` halfwords (`IDs >= 0x0100` use the high byte!).
- **Army Equipment Registry (`RAM 0x80196B00`, `278 × 4` bytes)**: Stores `totalOwned` and `equippedCount` per item ID (`packed save` encodes 9-bit + 7-bit per record). `inventory_recount_equipped` recounts `equippedCount` from active roster defaults and overrides.

## 32-Byte Item Record Schema (`statOff + B0..B27`)

| Byte(s) | Type | CLI `items` Field | Consumer & Exact Meaning |
|---|---|---|---|
| `B0` | `u8` | `equipType` | `1` 1H Sword, `2` 2H Sword, `3` Rapier, `4` 1H Axe, `5` 2H Axe (`6` unused), `7` Spear, `8` Whip, `9` Claw, `10` Bow, `11` Mace, `12` Staff, `13` Doll, `14` Light Shield, `15` Heavy Shield, `16` Light Armor, `17` Medium Armor, `18` Heavy Armor, `19` Robe, `20` Clothing, `21` Helm, `22` Headgear, `23` Spellbook, `24` Fan, `25` Accessory (`26..254` custom weapon types via `domain.set` `"weaponTypes"`). |
| `B1` | `u8` | `element` | `0` Physical, `1` Wind, `2` Flame, `3` Earth, `4` Water, `5` Virtue, `6` Bane, `7` Drakonite, `8` Variable (`0xF3` Plain Spellbook). |
| `B2` | `u8` | `grade` | Tier `0..11`; `grade == 0` items are destroyed instead of unequipped on scenario-end Zombie conversion (`scenario_end_update_fallen_transformations`). |
| `B4..B5` | `u16BE` | `price` | Shop buy price in Goth (sell price = `price / 2`). |
| `B6..B11` | `s8 × 6` | `str`, `int`, `agi`, `dex`, `vit`, `men` | Signed combat stat bonuses (`-128..127`); summed across all 4 slots in damage & accuracy/evasion. **Excluded** from manual promotion stat gates (`func_000BEDB8`) and mid-battle Golem `STR`/`VIT` gates (`battle_find_triggered_class_change`). |
| `B12` | `s8` | `b12Raw` | **Combat Luck modifier** (`equipment_get_luck_bonus`): added to effective Luck in `battle_compute_attack_amount` (damage + crit) and `battle_compute_hit_chance` (accuracy), **not** Sleep/Paralysis recovery (`func_0022EDD4`/`EC08`) or Angel Knight roll. Hidden on retail stat card unless `rules.set` `characterCardLuck: true`. |
| `B13..B19` | `s8 × 7` | `resPhys`, `resWind`, `resFire`, `resEarth`, `resWater`, `resVirtue`, `resBane` | Signed resistance modifiers summed with class `B24..B30` and clamped `[0, 100]`. |
| `B20..B21` | `u8 × 2` | `growthHpStr`..`growthLck` | Eight 2-bit (`0..3`) permanent level-up growth lanes (see [mechanics-growth.md](mechanics-growth.md)). |
| `B22` | `u8` | `b22Raw` | Bit `0x80`: **Unpurchasable / unique gear flag**—blocks auto-purchase during manual class change (`func_000BEDB8`, e.g., Dream Tiara, Ring of the Dead, Bloody Coat, Silvrleen). |
| `B23` | `u8` | `statusOnHit` / `b23Raw` | Bit `0x01`: **Anti-dragon offense (`+5%` `ctxA`)**; `0x02` Sleep, `0x04` Paralysis, `0x08` Petrification (`B23 == 8` exact triggers Golem -> Stone Golem); `0x10` **Undead lethal removal**; `0x20` Poison, `0x40` Power Up, `0x80` Power Down *(editor `game/items/weapon-hit.c`)*. |
| `B24` | `u8` | `b24Raw` | Bit `0x01`: **Anti-dragon defense (`+5%` `ctxD`)**; bits `0x02` Sleep, `0x04` Paralysis, `0x08` Petrification, `0x20` Poison **status immunities** (`func_00237890` / `func_002379AC`). |

## Slot Rules, Two-Handed Weapons, and Fixed Gear (`B42`)

- **Class Equipment Compatibility (`army_org_get_character_equipment` / `func_000bc718` / `func_000d1564`)**: Validates `equipType` against per-class equip masks, slot index (`0..3`), two-handed weapon rules (`equipType` `2` 2H Sword, `5` 2H Axe, `7` Spear on 2H classes, `10` Bow, `13` Doll block off-hand shields), and female-only clothing/ribbons/fans.
- **Fixed Equipment Mask (`class statOff + B42`, `classes.fixedEquipment`, `func_000431a8`)**:
  - 4-bit mask locking slots (`bit 0` Weapon, `bit 1` Body, `bit 2` Off-hand, `bit 3` Head; `0x0F` = `15` locks all 4 slots, used on Soldiers, Beasts, Dragons, Golems, Undead).
  - Locked slots cannot be manually changed in the Army Equipment screen.
- **Special Passive Item ID Checks in Code**:
  - **Decoy Cap (`0x00F2` / `242`)**: Doubles candidate terrain encounter rate in `func_0013c060`.
  - **Healing Censer (`accessory`)**: Shortens map rest recovery cycle in `stage_unit_tick_fatigue` (`game/movement/cycles.c`).
  - **Plain Spellbook (`0x00F3` / `243`)**: Adds `actor->element` (`1..4`) in `attack_resolve_effective_category` to act as elemental Book (`0xF4..0xF7`).
  - *(Note: **Angel's Brooch `0x0108`** is NOT checked by `scenario_end_update_fallen_transformations` scenario-end Angel Knight code despite player rumors!)*

## Modder reference

### Structured CLI & Editor Operations
- **Inspect & edit equipment stats, resistances, growth & weapon status**:
  - `{"op": "records", "table": "items", "ids": [1, 234, 255]}`
  - `{"op": "set", "table": "items", "ids": [1], "values": {"str": 10, "dex": 4, "price": 300, "statusOnHit": 32}}`
- **Create new equipment items (up to ROM/relocation capacity) or custom weapon types**:
  - `{"op": "create", "table": "items", "name": "Runeblade", "template": 1}`
  - `{"op": "domain", "name": "weaponTypes"}` / `{"op": "domain.set", "name": "weaponTypes", "value": {...}}` (compiles `game/items/weapon-types.c` so custom `equipType` `26..254` sort into shop weapon tabs and pass `lc_is_weapon`).
- **Edit class default gear & fixed-slot locks**:
  - `{"op": "set", "table": "classes", "ids": [2], "values": {"equipment0": 1, "equipment1": 159, "equipment2": 135, "equipment3": 220, "fixedEquipment": 0}}`.
- **Show equipment Luck (`B12`) on character stat cards**:
  - `{"op": "rules.set", "characterCardLuck": true}` (`game/tools/luck-module.s`).

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Runtime RAM | Role |
|---|---|---:|---:|---|
| `func_000431a8` | `game/accepted/library/src/lib/func_000431a8.c` | `0x000431A8` | `0x8016D2A8` | Class `fixedEquipment` (`B42`) mask getter via `B57` rule |
| `equipment_get_rank` / `equipment_is_weapon` | `game/accepted/library/src/lib/equipment_get_rank.c`, `equipment_is_weapon.c` | `0x00045514`, `0x000458F0` | `0x8016F614`, `0x8016F9F0` | Item stat/type getters (`D_8018C410`) |
| `equipment_find_weapon` / `equipment_find_spellbook` | `game/accepted/library/src/lib/equipment_find_weapon.c`, `equipment_find_spellbook.c` | `0x00045934`, `0x00045A50` | `0x8016FA34`, `0x8016FB50` | First equipped weapon and first equipped Spellbook resolvers |
| `army_org_get_character_equipment` / `func_000bc718` / `func_000d1564` | `game/accepted/library/src/lib/army_org_get_character_equipment.c`, `func_000bc718.c`, `func_000d1564.c` | `0x000BB47C`.. | `0x801CEA1C`.. | Army slot compatibility, two-handed clearing, and equip UI |
| `weapon-types.c` | `game/items/weapon-types.c` | in-place | in-place | Custom weapon-type predicates (`lc_is_weapon`, `lc_sort_shop`) |
| `weapon-hit.c` | `game/items/weapon-hit.c` | `0x0022A964` | `0x801E7694` | Extended 6-status weapon on-hit applier |

### Verification & Edge Cases
- **`statusOnHit` vs `b23Raw` Bit Sharing**: `items.statusOnHit` and `b23Raw` share byte `B23`! Setting `b23Raw` directly overwrites `statusOnHit` bits (`0x02, 0x04, 0x08, 0x20, 0x40, 0x80`), and remember `func_0022A964` tests `0x0E` (Sleep/Para/Petrify) before `0x20/0x40/0x80`.
- **Multi-Weapon First-Slot Precedence**: On classes that equip weapons in two slots, `equipment_find_weapon` scans slots `0..3` in order and returns the **first** weapon slot (`equipment0`). That first weapon sets the attack's weapon element and `statusOnHit`; the second weapon still contributes its stat and resistance bonuses.
- **Shared Default-Item `equipType` Side Effects**: Changing `equipType` on a retail item changes it for **every** class that references that item in `equipment0..equipment3`. Create a new item (`create` `table: "items"`) if only one class needs a different weapon or armor category.
- **Enemy Cohort Equipment Constructor (`func_00195410`)**: `ESET` / `enemydat` templates supply at most **2** equipment override IDs per cohort; `func_00195410` installs each into its compatible slot (`0..3`), leaving remaining slots at `0x0000` (class defaults).
