#include "game/army_org_inventory_menu.h"
#include "game/character_record.h"
#include "common/bcopy.h"

void func_000cac4c(void)
{
    u8 *menu = g_army_org_workspace;
    s16 phase = *(s16 *)(menu + 0x122);
    s16 *cursor;
    u8 previous_category, previous_index;
    s32 changed;
    u16 buttons;
    u16 action, current, saved, selected;

    switch (phase) {
    case 0:
        menu[0x1DFE] = 3;
        g_army_org_workspace[0x9A] = 1;
        selected = ROW_INDEX(g_army_org_workspace, SELECTION(g_army_org_workspace));
        show_inventory_entry(selected);
        MENU_PHASE++;
        break;
    case 1:
        cursor = &SELECTION(menu);
        previous_index = (u8)ROW_INDEX(menu, SELECTION(menu));
        changed = 0;
        buttons = D_800E8700;
        previous_category = menu[0x9D];
        if (buttons & 0x200) {
            func_000cc2ac(-1);
        } else if (buttons & 0x100) {
            func_000cc2ac(1);
        } else {
            action = func_000c8d28(cursor);
            switch (action) {
            case 1:
                g_army_org_workspace[0x60B] = 9;
                if (g_army_org_workspace[0x9A] == 1) {
                    u8 *active;
                    army_org_play_sound_effect(6);
                    active = g_army_org_workspace;
                    SAVED_SELECTION(menu) = *cursor;
                    active[0x9A] = 2;
                } else {
                    army_org_play_sound_effect(0);
                    current = ROW_INDEX(g_army_org_workspace, *cursor);
                    saved = ROW_INDEX(g_army_org_workspace, SAVED_SELECTION(menu));
                    changed = 1;
                    if (CATEGORY(g_army_org_workspace) >= 7) {
                        ScenarioInventory entry;
                        memcpy(&g_item_inventory[current], &entry, sizeof(entry));
                        memcpy(&g_item_inventory[saved], &g_item_inventory[current], sizeof(entry));
                        memcpy(&entry, &g_item_inventory[saved], sizeof(entry));
                    } else {
                        InventoryEntry entry;
                        memcpy(&g_equipment_inventory[current], &entry, sizeof(entry));
                        memcpy(&g_equipment_inventory[saved], &g_equipment_inventory[current], sizeof(entry));
                        memcpy(&entry, &g_equipment_inventory[saved], sizeof(entry));
                    }
                    g_army_org_workspace[0x9A] = 1;
                }
                break;
            case 2:
                army_org_play_sound_effect(8);
                if (g_army_org_workspace[0x9A] == 2) {
                    g_army_org_workspace[0x9A] = 1;
                } else {
                    MENU_PHASE = 99;
                }
                break;
            case 3:
                break;
            default:
                func_000c8f04(cursor);
            }
        }
        selected = ROW_INDEX(g_army_org_workspace, *cursor);
        if (changed || selected != previous_index || g_army_org_workspace[0x9D] != previous_category) {
            show_inventory_entry(selected);
        }
        break;
    case 99:
        func_000b4bb8();
        break;
    }
}
