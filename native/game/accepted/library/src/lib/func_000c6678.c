#include "game/army_org.h"
#include "game/equipment_data.h"
#include "game/army_org_inventory_menu.h"
#include "common/bcopy.h"

typedef struct MenuList {
    u8 values[6];
    u8 flags[6];
    u8 last;
} MenuList;
extern MenuList D_801939E9[];

typedef struct SortName {
    u8 reserved[7];
    u8 key;
} SortName;
#define SORT_NAMES (*(SortName ***)(g_army_org_workspace + 0x1E24))

void func_000c6678(void)
{
    s32 first, second, key, comparison, sort_key;
    s32 first_index, second_index, first_id, second_id, last;
    u8 reverse, category;

    category = (u8)(CATEGORY(g_army_org_workspace) - 1);
    last = ARMY_ORG_WORKSPACE->field_1DED - 1;

    if (category < 6) {
        for (first = 0; first < last; first++) {
            first_index = ROW_INDEX(g_army_org_workspace, first);
            first_id = g_equipment_inventory[first_index].equipment_id;
            for (second = first + 1; second <= last; second++) {
                second_index = ROW_INDEX(g_army_org_workspace, second);
                second_id = g_equipment_inventory[second_index].equipment_id;
                key = 0;
                do {
                    sort_key = D_801939E9[category].values[key];
                    reverse = D_801939E9[category].flags[key];
                    switch (sort_key) {
                    case 0:
                        comparison = g_equipment_table[second_id].category - g_equipment_table[first_id].category;
                        break;
                    case 1:
                        if (category == 1) {
                            comparison = equipment_get_strength_bonus(second_id) - equipment_get_strength_bonus(first_id);
                        } else {
                            comparison = equipment_get_physical_resistance_bonus((u16)second_id) - equipment_get_physical_resistance_bonus((u16)first_id);
                        }
                        break;
                    case 2:
                        comparison = g_equipment_table[second_id].element - g_equipment_table[first_id].element;
                        break;
                    case 3:
                        comparison = g_equipment_inventory[second_index].total_count - g_equipment_inventory[first_index].total_count;
                        break;
                    case 4:
                        comparison = g_equipment_table[second_id].price - g_equipment_table[first_id].price;
                        break;
                    case 5:
                    default:
                        comparison = SORT_NAMES[0][second_id].key - SORT_NAMES[0][first_id].key;
                        break;
                    }
                    key++;
                } while (!comparison && key <= D_801939E9[category].last);
                if (reverse) {
                    comparison = -comparison;
                }
                if (comparison < 0) {
                    InventoryEntry swap;
                    memcpy(&g_equipment_inventory[first_index], &swap, sizeof(swap));
                    memcpy(&g_equipment_inventory[second_index], &g_equipment_inventory[first_index], sizeof(swap));
                    memcpy(&swap, &g_equipment_inventory[second_index], sizeof(swap));
                    first_id = second_id;
                }
            }
        }
    } else {
        for (first = 0; first < last; first++) {
            first_index = ROW_INDEX(g_army_org_workspace, first);
            first_id = g_item_inventory[first_index].field00;
            for (second = first + 1; second <= last; second++) {
                second_index = ROW_INDEX(g_army_org_workspace, second);
                second_id = g_item_inventory[second_index].field00;
                key = 0;
                do {
                    sort_key = D_801939E9[category].values[key];
                    reverse = D_801939E9[category].flags[key];
                    switch (sort_key) {
                    case 0:
                        comparison = ITEM_TABLE[second_id].field_04[0] - ITEM_TABLE[first_id].field_04[0];
                        break;
                    case 1:
                    case 2:
                        comparison = 0;
                        break;
                    case 3:
                        comparison = g_item_inventory[second_index].field03 - g_item_inventory[first_index].field03;
                        break;
                    case 4:
                        comparison = ITEM_TABLE[second_id].price - ITEM_TABLE[first_id].price;
                        break;
                    case 5:
                    default:
                        comparison = SORT_NAMES[1][second_id].key - SORT_NAMES[1][first_id].key;
                        break;
                    }
                    key++;
                } while (!comparison && key <= D_801939E9[category].last);
                if (reverse) {
                    comparison = -comparison;
                }
                if (comparison < 0) {
                    ScenarioInventory swap;
                    memcpy(&g_item_inventory[first_index], &swap, sizeof(swap));
                    memcpy(&g_item_inventory[second_index], &g_item_inventory[first_index], sizeof(swap));
                    memcpy(&swap, &g_item_inventory[second_index], sizeof(swap));
                    first_id = second_id;
                }
            }
        }
    }
}
