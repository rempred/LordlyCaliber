#include "game/army_org_inventory_menu.h"
#include "game/character_record.h"

extern s32 D_801939DC[];
void func_000b4a70(s32 message);
u8 *func_000b8e70(s32 id);
u16 func_000bb584(u8 remove, u16 id);
u16 func_000bb694(u8 remove, u16 id);

static inline u16 check_inventory(u8 remove, u16 index)
{
    if (CATEGORY(g_army_org_workspace) >= 7) {
        return func_000bb584(remove, g_item_inventory[index].field00);
    }
    return func_000bb694(remove, g_equipment_inventory[index].equipment_id);
}

void func_000ca7e8(void)
{
    u8 *menu = g_army_org_workspace;
    s16 *cursor;
    u8 previous_category, previous_index;
    u16 action, current, removable, equipped, buttons;

    switch (*(s16 *)(menu + 0x122)) {
    case 0:
        menu[0x9A] = 1;
        g_army_org_workspace[0x1DFE] = 8;
        g_army_org_workspace[0x9C] = 1;
        g_army_org_workspace[0x1E2C] = 2;
        current = ROW_INDEX(g_army_org_workspace, SELECTION(g_army_org_workspace));
        show_inventory_entry(current);
        MENU_PHASE++;
        break;
    case 1:
        cursor = &SELECTION(menu);
        buttons = D_800E8700;
        previous_category = menu[0x9D];
        previous_index = (u8)ROW_INDEX(menu, SELECTION(menu));
        if (buttons & 0x200) {
            func_000cc2ac(-1);
        } else if (buttons & 0x100) {
            func_000cc2ac(1);
        } else {
            action = func_000c8d28(cursor);
            switch (action) {
            case 1:
                army_org_play_sound_effect(6);
                current = ROW_INDEX(g_army_org_workspace, *cursor);
                if (CATEGORY(g_army_org_workspace) >= 7) {
                    equipped = g_item_inventory[current].field02;
                } else {
                    equipped = g_equipment_inventory[current].equipped_count;
                }
                if (!equipped) {
                    if (CATEGORY(g_army_org_workspace) >= 7) {
                        func_000b4a70(0x40076);
                    } else {
                        func_000b4a70(0x40015);
                    }
                } else {
                    removable = check_inventory(0, current);
                    if (!removable) {
                        func_000b4a70(CATEGORY(g_army_org_workspace) >= 7 ? 0x40029 : 0x40028);
                    } else {
                        MENU_PHASE++;
                        D_801939DC[0] = removable;
                        D_801939DC[1] = equipped;
                        func_000b4a70(equipped != removable ? 0x4002F : 0x4002E);
                        func_000b8e70(0x100);
                    }
                }
                break;
            case 2:
                army_org_play_sound_effect(8);
                MENU_PHASE = 99;
                break;
            default:
                func_000c8f04(cursor);
            }
        }
        current = ROW_INDEX(g_army_org_workspace, *cursor);
        if (current != previous_index || g_army_org_workspace[0x9D] != previous_category) {
            show_inventory_entry(current);
        }
        break;
    case 2:
        if (menu[0x9B] == 0) {
            current = ROW_INDEX(menu, SELECTION(menu));
            check_inventory(1, current);
        }
        MENU_PHASE--;
        break;
    case 99:
        menu[0x1DFE] = 3;
        g_army_org_workspace[0x1E2C] = 0;
        func_000b4bb8();
        break;
    }
}
