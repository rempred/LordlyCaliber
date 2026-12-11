#include "game/army_org_selection_list.h"

extern u16 D_800E8100;
extern s32 func_000b31c0(void);
extern s32 func_000b246c(void);
extern u8 func_000c9324(void);
extern void func_000B0BFC(s32 index, s32 direction);
extern void func_000c6fe8(u16 member);
extern void army_org_play_sound_effect(s32 sound);
extern u8 *func_000b8e70(s32 id);
extern void func_000b8bf0(void);

#define LIST_AT(index) ((ArmyOrgSelectionCursor *)(g_army_org_workspace + (0x134 + (index) * sizeof(ArmyOrgSelectionCursor))))
#define HALF_AT(offset) (*(u16 *)(g_army_org_workspace + (offset)))

void func_000b1f4c(s32 list_index, u8 check_action, u8 input_mode)
{
    ArmyOrgSelectionCursor *list;
    u8 list_number = (u8)list_index;
    u8 action_enabled = check_action;
    u8 mode = input_mode;
    s32 direction;
    s32 previous_page, previous_cursor;
    s32 previous_mode;
    u16 previous_formation_slot, previous_legion_slot;
    u8 action;
    u8 changed;
    s32 index;

    action = 0;
    if (mode == 1) {
        direction = func_000b31c0();
    } else {
        direction = -1;
        if (!mode) {
            direction = func_000b246c();
        }
    }
    list = LIST_AT(list_number);
    previous_mode = list->mode;
    previous_page = list->page;
    previous_cursor = list->cursor;
    previous_formation_slot = HALF_AT(0x19A);
    previous_legion_slot = HALF_AT(0x198);
    HALF_AT(0x1A4) = HALF_AT(0x18A);
    if (action_enabled) {
        action = func_000c9324();
        if (action) {
            list->previous_mode = previous_mode;
            list->previous_cursor = previous_cursor;
            list->previous_page = previous_page;
        }
    }
    if (!(D_800E8100 & 0xC000)) {
        if (direction >= 0) {
            func_000B0BFC(list_number, direction);
        }
    }
    if (list_number == 0) {
        HALF_AT(0x184) = list->cursor;
    }
    if (mode == 1) {
        if (list_number) {
            goto refresh_selection;
        }
        if (HALF_AT(0x182) <= 1) {
            goto refresh_selection;
        }
        if (HALF_AT(0x182) == 6) {
            goto refresh_selection;
        }
    }
    HALF_AT(0x182) = list->page;

refresh_selection:
    func_000b22e0();
    if (HALF_AT(0x1A4) != HALF_AT(0x18A) && g_army_org_workspace[0x99]) {
        HALF_AT(0x1A6) = HALF_AT(0x1A4);
        func_000c6fe8(HALF_AT(0x18A));
    }
    changed = 0;
    if (previous_formation_slot != HALF_AT(0x19A)) {
        HALF_AT(0x1A2) = previous_formation_slot;
        changed++;
    }
    if (previous_legion_slot != HALF_AT(0x198)) {
        changed++;
        HALF_AT(0x1A0) = previous_legion_slot;
        list->previous_cursor = previous_cursor;
        list->previous_page = previous_page;
        list->previous_mode = previous_mode;
    }
    if (list->cursor != previous_cursor || ((previous_page != list->page) | (changed != 0))) {
        if (HALF_AT(0xA4) & 0x800) {
            HALF_AT(0xA4) &= ~0x800;
        } else {
            army_org_play_sound_effect(0x2E2);
        }
    }
    if (mode == 1) {
        return;
    }
    for (index = 0; index < 1; index++) {
        list = LIST_AT(index);
        if (list->cursor != (u16)previous_cursor || list->page != (u16)previous_page) {
            list->previous_cursor = previous_cursor;
            list->previous_page = previous_page;
            list->previous_mode = previous_mode;
            list->duration = g_army_org_workspace[0x609] == 2 ? 0x70 : 0x80;
            list->active_step = 1;
            if (g_army_org_workspace[0x99] == 1) {
                g_army_org_workspace[0x609] = 0;
            }
        }
    }
    if (!g_army_org_workspace[0x99]) {
        if (((ArmyOrgSelectionCursor *)(g_army_org_workspace + (list_number << 5) + 0x134))->page != previous_page) {
            if (func_000b8e70(0) && !g_army_org_workspace[0x99]) {
                list = LIST_AT(list_number);
                if (!func_000b8e70(2)) {
                    if (((list->field_04 == 3 && list->previous_page == 4) ||
                         (list->field_04 == 4 && list->previous_page == 3)) && list->mode == 2) {
                        return;
                    }
                    func_000b8bf0();
                }
            }
        } else if (action) {
            func_000b8bf0();
        }
    }
}
