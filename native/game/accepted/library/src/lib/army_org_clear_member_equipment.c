/*
 * Select a roster member and preview the removal of stored equipment.
 * Clear the four stored slots and update inventory counts on confirmation.
 */
#include "game/army_org.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_sprite_preview.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

extern u8 D_801939D4;
void army_org_show_message(s32 message);
void func_000BA2C0(s32 list_index, s32 selection);
u16 army_org_update_selection_list_flags(u8 member, u16 mask, u8 mode);
void army_org_create_selection_panel(void);
void army_org_clear_member_flags(s32 flags, s32 mode);
s32 army_org_check_member_selection(u8 member, u16 mask, u8 mode);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_expand_member_preview(void);
void army_org_update_default_selection(void);
void func_000c4a40(void *buffer, s32 mode);
void army_org_collapse_member_preview(void);
void army_org_update_primary_selection(u8 squad, u8 mode);
void army_org_clear_stored_equipment(u8 member);
void army_org_reset_menu_after_action(void);

typedef struct {
    u8 pad_000[0x98];
    u8 field_98;
    u8 detail_open;
    u8 pad_09A;
    u8 dialog_result;
    u8 pad_09C[3];
    u8 field_9F;
    u8 pad_0A0[4];
    u16 context_flags;
    u8 pad_0A6[0x122 - 0xA6];
    s16 phase;
    u8 pad_124[0x130 - 0x124];
    u16 display_flags;
    u8 pad_132[2];
    ArmyOrgSelectionCursor list;
    u8 pad_154[0x18A - 0x154];
    s16 member;
    u8 pad_18C[0x610 - 0x18C];
    u8 point_list[0x40];
    u8 pad_650[0x10A9 - 0x650];
    u8 field_10A9;
    u8 pad_10AA[2];
    s32 field_10AC;
    u8 pad_10B0[0x10C4 - 0x10B0];
    s16 preview_open;
} MemberMenu;

#define MENU ((MemberMenu *)g_army_org_workspace)

void func_000D0B84(void)
{
    s16 selected_member;
    s16 phase;
    s16 preview_member;
    s32 selection_result;
    s32 preview_result;
    s32 mode;
    u16 selection_message;
    s32 preview_message;
    u8 *buffer;

    phase = MENU->phase;
    switch (phase) {
    case 0:
        MENU->phase = phase + 1;
        army_org_show_message(0x50017);
        return;
    case 1: {
        MemberMenu *menu = MENU;
        MemberMenu *display;
        menu->list.mode = 1;
        display = MENU;
        menu->list.active = 14;
        display->display_flags = 14;
        func_000BA2C0(0, 2);
        MENU->phase++;
    }
        /* fall through */
    case 2:
        army_org_update_selection_list_flags(0, 0x1E3, 7);
        MENU->field_10AC = 0x309;
        MENU->preview_open = 1;
        army_org_create_selection_panel();
        MENU->phase = 4;
        army_org_push_menu_state(10, 0, 0);
        return;
    case 3:
        MENU->field_10AC = 0x309;
        MENU->preview_open = 1;
        army_org_update_list_selection(0, 0, 2);
        MENU->phase++;
    /* fall through */
    case 4:
        if (D_800E8100 & 0x1000) {
            selected_member = MENU->member;
            if (selected_member == ARMY_ORG_EMPTY_SLOT) {
                goto empty_member;
            }
            D_801939D4 = (u8)selected_member;
            buffer = MENU->point_list;
            mode = MENU->field_98;
            mode ^= 1;
            mode = !mode;
            goto open_member_window;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            MENU->preview_open = 0;
            army_org_clear_member_flags(0x80, 2);
            MENU->phase = 99;
            return;
        }
        selection_message = 0;
        if (D_800E8100 & 0x8000) {
            selection_result = army_org_check_member_selection((u8)MENU->member, 0x1E3, 7);
            switch (selection_result) {
            case -1:
                army_org_play_sound_effect(6);
                MENU->field_9F = 1;
                MENU->detail_open = 1;
                MENU->list.mode = 1;
                MENU->field_10A9 = 9;
                army_org_set_direction_cursor(0x11A, 0xA6, 1);
                func_000c6fe8((u16)MENU->member);
                MENU->context_flags |= 0x40;
                army_org_expand_member_preview();
                MENU->phase++;
                army_org_push_menu_state(10, 0, 0);
                break;
            case 1:
                selection_message = 0x32;
                break;
            case 2:
                selection_message = 0x33;
                break;
            case 6:
            case 7:
                selection_message = 0x34;
                break;
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 9:
                selection_message = 0x51;
                break;
            }
            if (selection_message == 0) {
                return;
            }
            army_org_show_message(selection_message | 0x40000);
            return;
        }
        army_org_update_default_selection();
        return;
    case 5:
        if (D_800E8100 & 0x1000) {
            preview_member = MENU->member;
            if (preview_member == ARMY_ORG_EMPTY_SLOT) {
empty_member:
                army_org_play_sound_effect(7);
                return;
            }
            D_801939D4 = (u8)preview_member;
            buffer = MENU->point_list;
            mode = 5;
open_member_window:
            func_000c4a40(buffer, mode);
            army_org_push_menu_state(13, 1, 0);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            MENU->field_9F = 0;
            MENU->detail_open = 0;
            MENU->field_10A9 = 0;
            army_org_set_direction_cursor(0, 0, 0);
            army_org_collapse_member_preview();
            {
                u16 previous_phase = MENU->phase - 1;
                MENU->context_flags &= ~0x40;
                MENU->phase = previous_phase;
            }
            army_org_push_menu_state(10, 0, 0);
            return;
        }
        preview_message = 0;
        if (D_800E8100 & 0x8000) {
            preview_result = army_org_check_member_selection((u8)MENU->member, 0x1E3, 7);
            switch (preview_result) {
            case -1:
                MENU->preview_open = 0;
                MENU->phase++;
                army_org_show_message(0x40019);
                break;
            case 1:
                preview_message = 0x32;
                break;
            case 2:
                preview_message = 0x33;
                break;
            case 6:
            case 7:
                preview_message = 0x34;
                break;
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 9:
                preview_message = 0x51;
                break;
            }
            if (preview_message == 0) {
                return;
            }
            army_org_show_message(preview_message | 0x40000);
            return;
        }
        army_org_update_primary_selection(0, 1);
        return;
    case 6:
        if (!MENU->dialog_result) {
            army_org_clear_stored_equipment((u8)MENU->member);
            ARMY_ORG_WORKSPACE->members[MENU->member].flags |= 0x80;
        }
        MENU->field_10A9 = 0;
        army_org_set_direction_cursor(0, 0, 0);
        MENU->field_9F = 0;
        MENU->detail_open = 0;
        army_org_collapse_member_preview();
        MENU->phase = 3;
        MENU->context_flags &= ~0x40;
        army_org_push_menu_state(10, 0, 0);
        return;
    case 99:
        MENU->context_flags &= ~0x40;
        army_org_reset_menu_after_action();
    }
}
