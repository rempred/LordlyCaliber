[Game systems index](game-systems.md)

# Shops

Technical reference for `shopcsv.bin` (archive `#751`), stronghold shop assignment (`ktenmain` byte `27`), combined equipment/consumable stock construction (`func_0019BE40`), category/price sorting (`func_0019B800` / `weapon-types.c`), and Melphy's wandering shop (`shopId` `41` / Tempest dynamic pricing `func_0019BD14`) in *Ogre Battle 64* (US Rev 0).

## Retail vs Editor-Adapted Shop Architecture

1. **Stronghold Binding (`ktenmain` `B27` / `world.towns.shopId`)**:
   - Each 28-byte stronghold record holds `facilities` (`bit 0` = has shop, `bit 1` = Witch's Den) and 1-based `shopId` at byte `27` (`0` = no shop; retail `shopcsv.bin` defines `35` normal shops `1..35` after empty sentinel slot `0`).
2. **Retail Combined Stock Builder (`func_0019BE40`, z64 `0x0019BE40`, Shop overlay)**:
   - Allocates a `0x200`-byte `u16` buffer at `D_80219F20` (`RAM 0x80219F20`).
   - Hard-codes the **7 retail consumables `1, 2, 3, 4, 5, 6, 8`** (`Heal Leaf`, `Heal Seed`, `Heal Pack`, `Power Fruit`, `Angel Fruit`, `Revive Stone`, `Quit Gate` - skipping `7` `Altar of Resurrection`), then appends each `shopcsv.bin` equipment ID with **bit 15 set (`item | 0x8000`)**.
   - `func_001977E0` splits `D_80219F20` into `D_8021A010` (up to **50** equipment IDs, bit 15 stripped) and `D_8021A0D8` (retail **15** consumable IDs; **expanded by editor C adaptations** `game/shops/stock.c` & `game/shops/func_001977E0.c`..`game/shops/func_0019A294.c` so each shop has its own authored consumable list!).
3. **Category & Price Sorting (`func_0019B800` / `game/items/weapon-types.c`)**:
   - Sorts `D_8021A010` into 6 UI category tabs (Weapons, Shields, Body Armor, Helms, Spellbooks, Accessories - custom weapon types `26..254` join Weapons via `lc_equipment_group`), then sorts ascending by `price` within each tab.
   - Buy price = `item.price` (`B4..B5` equipment, `B4..B5` consumable); sell price = `floor(price / 2)`.

## Melphy's Wandering Shop & Dynamic Tempest Pricing (`func_0019BD14`)

- **Wandering Shop (`shopId == 41` / `0x29`, opened via `func_0010bb2c` & world/Area Investigation events)**: Special late-game / post-clear shop selling rare equipment and **Tempest (`itemId = 250` / `0x00FA`)**.
- **Tempest Dynamic Calendar Price (`func_0019BD14`, z64 `0x0019BD14`)**: Whenever `itemId == 250` (`0xFA`) appears in a shop's price comparison or purchase handler, `func_0019BD14` overrides its table `price` by counting elapsed campaign days from `Year 251 (0xFB), Month 4 (Sombra), Day 1` (`D_80196A30..0x80196A33`):
  ```text
  tempestPrice = min(60000, 30000 + elapsedDays * 20)     # 30,000 Goth on Day 1 -> 60,000 cap at 1,500+ days
  ```

## Standard-Equipment Bulk Buying (`army_org_build_purchasable_class_list`)

In Army Management / Shop `Buy Standard Equipment`, `army_org_build_purchasable_class_list` lists discovered classes whose class-line entry (`0x000DBD2C + 2 * classId`) has **bit 7 (`0x80`, `promotions.equipmentSetListed`)** set, allowing players to buy a class's 4 default items in one transaction (independent of `shopcsv.bin`).

## Modder reference

### Structured CLI & Editor Operations
- **Inspect & edit shop equipment and per-shop consumable catalogs**:
  - `{"op": "shops", "ids": [1, 2, 35]}`
  - `{"op": "shop.set", "id": 1, "equipment": [1, 94, 135, 159, 220], "consumables": [1, 2, 3, 4, 5, 6, 7, 8]}` (automatically installs `game/shops/stock.c` and the 4 adapted shop consumers `shop_update_purchase_menu.c`..`shop_draw_purchase_totals.c` when consumables or custom shops are edited!).
- **Create a new shop & bind it to a stronghold**:
  - `{"op": "create", "kind": "shops", "name": "Custom Armory"}`
  - `{"op": "shop.set", "id": 36, "assignTownId": 2}` or `{"op": "world.town.set", "id": 2, "facilities": 1, "shopId": 36}` (`facilities`: `1` = Shop, `2` = Witch's Den, `3` = Both).
- **Edit item buy/sell prices**:
  - `{"op": "set", "table": "items", "ids": [1], "values": {"price": 240}}`
  - `{"op": "set", "table": "consumables", "ids": [1], "values": {"price": 50}}`
- **Toggle `Buy Standard Equipment` class listing**:
  - `{"op": "promotion.set", "classId": 6, "equipmentSetListed": true}`.

### Pure-C Functions, Adaptations & Native Owners

| Symbol | Pure-C / Adaptation File | z64 ROM | Shop RAM (sample delta `+0x8007D7A0`) | Role |
|---|---|---:|---:|---|
| `func_0019BE40` | `game/accepted/library/src/lib/shop_build_stronghold_stock.c`, `game/shops/stock.c` | `0x0019BE40` | `0x802195E0` | Builds combined consumable + `0x8000` equipment list at `D_80219F20` |
| `func_0019BD14` | `game/accepted/library/src/lib/shop_calculate_equipment_250_price.c` | `0x0019BD14` | `0x802194B4` | Dynamic `30000 + 20 * days` price for Tempest (`itemId 250`) |
| `func_001977E0` | `game/accepted/library/src/lib/shop_update_purchase_menu.c`, `game/shops/func_001977E0.c` | `0x001977E0` | `0x80214F80` | Shop state machine & `D_8021A010` / `D_8021A0D8` list splitter |
| `func_001989C4` / `94B4` / `A294` | `game/accepted/library/src/lib/shop_draw_stock_list.c`.., `game/shops/func_001989C4.c`.. | `0x001989C4`.. | `0x80216164`.. | Shop buy/sell UI panels, empty-tab cursor guard (`selection-guard.c`) |
| `func_0010bb2c` | CLI `read` by symbol | `0x0010BB2C` | `0x801B73EC` | Scenario stronghold shop entry launcher |
| `weapon-types.c` | `game/items/weapon-types.c` | in-place | in-place | Category grouping & price sort (`lc_sort_shop`) |

### Verification & Edge Cases
- **Zero-Price Shop Divide-by-Zero Crash (`0x80218B7C`)**: Stocking any `price == 0` item in a shop causes a divide-by-zero exception (`BREAK 0x01C00` at `RAM 0x80218B7C` inside `func_0019B26C`) when the buy panel divides war funds by item price. Only dated Item `250` (Tempest, priced dynamically by `func_0019BD14`) is exempt. New items default to `price: 100`, and export blocks any `price == 0` item stocked in a shop.
- **`50` Equipment / `D_8021A010` Ceiling**: `D_8021A010` allocates `50 × 4` bytes (`0xC8`). Never assign more than **50** equipment items to a single shop (`shop.set` enforces bounds; raw binary edits exceeding 50 overflow into `D_8021A0D8`!).
- **High Equipment IDs (`0xE1..0x115`) in `shopcsv.bin`**: All IDs in `shopcsv.bin` belong to the `items` (equipment) namespace (`e.g., 0xF5 = Book of Flame`), never consumables; per-shop consumables are stored via the editor's `game/shops/stock.c` adaptation.
