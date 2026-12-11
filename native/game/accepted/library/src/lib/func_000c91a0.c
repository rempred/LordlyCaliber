#include "game/army_org.h"

extern u16 D_800E8100, D_800E8700;
void func_000bc684(void);
void army_org_build_purchasable_class_list(void);
void army_org_play_sound_effect(s32 sound);

enum {
    MENU_FLAGS_OFFSET = 0x130,
    SELECTED_CLASS_OFFSET = 0x5E8,
    POSITION_OFFSET = 0x5EA,
    CLASS_COUNT_OFFSET = 0x1BFC,
    CLASS_LIST_OFFSET = 0x1C0E
};

#define MENU_U16(base, offset) (*(u16 *)((base) + (offset)))

s32 func_000c91a0(void)
{
    u8 *menu = g_army_org_workspace;
    u16 buttons = D_800E8100;
    u16 selected = MENU_U16(menu, POSITION_OFFSET);
    u8 previous = selected;
    s32 action = 0;

    if (buttons & 0x1000) {
        action = 3;
    } else if (buttons & 0x8000) {
        action = 1;
    } else if (buttons & 0x4000) {
        army_org_play_sound_effect(1);
        action = 2;
    } else {
        buttons = D_800E8700;
        if (buttons & 0x0800) {
            if (selected & 3) MENU_U16(menu, POSITION_OFFSET) = selected - 1;
        } else if (buttons & 0x0400) {
            if ((selected & 3) != 3) MENU_U16(menu, POSITION_OFFSET) = selected + 1;
        } else if (buttons & 0x0200) {
            if (selected - 4 >= 0) MENU_U16(menu, POSITION_OFFSET) = selected - 4;
        } else if (buttons & 0x0100) {
            if (selected / 4 < (MENU_U16(menu, CLASS_COUNT_OFFSET) - 1) / 4)
                MENU_U16(menu, POSITION_OFFSET) = selected + 4;
        }
    }
    {
        u8 *changed = g_army_org_workspace;
        if (previous != MENU_U16(changed, POSITION_OFFSET)) {
            if (MENU_U16(changed, POSITION_OFFSET) >= MENU_U16(changed, CLASS_COUNT_OFFSET)) {
                MENU_U16(changed, POSITION_OFFSET) = MENU_U16(changed, CLASS_COUNT_OFFSET) - 1;
            }
            changed = g_army_org_workspace;
            {
                s32 offset = MENU_U16(changed, POSITION_OFFSET) * 2;
                MENU_U16(changed, SELECTED_CLASS_OFFSET) = *(u16 *)((u32)changed + offset + CLASS_LIST_OFFSET) & 0x7F;
            }
            func_000bc684();
            if (MENU_U16(g_army_org_workspace, MENU_FLAGS_OFFSET) & 0x200) army_org_build_purchasable_class_list();
        }
    }
    return action;
}
