/*
 * Pick an occupied formation cell and a destination within one squad.
 * Validate the proposed move before swapping the saved and current slots.
 */
#include "game/army_org_action_menu.h"
#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK ARMY_ORG_ACTION_MENU

extern u8 D_801939D5;
void army_org_show_message(s32 message);
void func_000BA2C0(s32 type, s32 mode);
void army_org_create_selection_panel(void);
s32 army_org_create_window(u16 kind, u8 mode, ArmyOrgWindowCallback draw, s16 x, s16 y, s16 w, s16 h);
void army_org_draw_squad_formation_preview(s32 first, s32 window, u8 alternate);
void army_org_draw_selection_summary(s32 first, s32 window, u8 alternate);
void army_org_close_window_by_id(s32 id);
s32 army_org_check_squad_selection(u8 squad, u16 checks, u8 mode);
void army_org_update_primary_selection(u8 first, u8 second);
void army_org_clear_squad_flags(s32 clear, s32 set);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_show_member_comparison_panels(void);
u8 *army_org_find_window(s32 id);
void army_org_get_selection_panel_bounds(s16 *x, s16 *y, s16 *right, s16 *bottom);
void army_org_transition_window_callback(u8 *slot, ArmyOrgWindowCallback draw, s32 x, s32 y, s32 right, s32 bottom);
void army_org_move_formation_cursor(s32 squad);
s32 army_org_read_menu_direction(void);
void army_org_update_squad_slot_marker(u8 squad);
void func_000c4a40(void *buffer, s32 mode);
u8 army_org_check_formation_action(u8 *message);
void army_org_swap_squad_formation_slots(s32 squad, s32 from, s32 to);
void army_org_reset_menu_after_action(void);

static inline void inspect_member(ArmyOrgActionMenu *menu)
{
    if (menu->selected_squad >= 0x80) {
        army_org_play_sound_effect(7);
    } else {
        func_000c4a40(menu->preview, 10);
        army_org_push_menu_state(13, 1, 0);
    }
}

void func_000d558c(void)
{
    ArmyOrgActionMenu *menu = WORK;
    s16 phase = menu->menu_phase;
    s16 x, y, right, bottom;
    u8 message;
    u16 buttons;
    switch (phase) {
    case 0:
        menu->menu_phase++;
        army_org_show_message(0x5000E);
        break;
    case 1: {
        ArmyOrgActionMenu *active;
        s16 position;
        menu->field_14D = 2;
        active = WORK;
        menu->field_136 = 12;
        active->selection_flags = 12;
        active->menu_flags |= 0x1000;
        func_000BA2C0(0, 3);
        {
            ArmyOrgActionMenu *cursor;
            cursor = WORK;
            position = cursor->list_position;
            if (position > 0 && (s16)(position % 2) == 1) {
                cursor->list_position = position - 1;
            }
        }
        WORK->field_097 = 1;
        WORK->menu_phase++;
    }
        /* fall through */
    case 2:
        army_org_create_selection_panel();
        army_org_create_window(0x12, 10, army_org_draw_squad_formation_preview, 24, 169, 180, 224);
        WORK->menu_phase++;
        /* fall through */
    case 3:
        WORK->field_09A = 0;
        WORK->menu_phase++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            if (menu->selected_squad < 0x80) {
                D_801939D5 = menu->selected_squad;
                func_000c4a40(menu->preview, 2);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK->menu_flags &= ~0x1000;
            army_org_close_window_by_id(0x12);
            WORK->menu_phase = 99;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)menu->selected_squad, 8, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                WORK->menu_phase++;
                if (WORK->field_09E) {
                    WORK->field_09E = 0;
                    army_org_show_message(0x50003);
                }
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_update_primary_selection(0, 0);
        }
        break;
    case 5:
        army_org_clear_squad_flags(0x80, 2);
        WORK->field_09A = 0;
        WORK->formation_slot = 4;
        WORK->selected_member = WORK->squads[WORK->selected_squad].members[WORK->formation_slot];
        army_org_set_direction_cursor(282, 180, 1);
        {
            ArmyOrgActionMenu *effect = WORK;
            ArmyOrgActionMenu *display;
            u8 enabled = 1;
            effect->field_10B9 = enabled;
            display = WORK;
            effect->field_10BC = 777;
            effect->field_10C6 = 1;
            display->field_10B8 = 0;
            WORK->field_0A2 = enabled;
        }
        army_org_show_member_comparison_panels();
        WORK->menu_phase++;
        army_org_push_menu_state(10, 0, 3);
        break;
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_member(menu);
        } else if (buttons & 0x4000) {
            u8 *slot;
            army_org_play_sound_effect(1);
            slot = army_org_find_window(0);
            WORK->field_14D = 2;
            army_org_set_direction_cursor(0, 0, 0);
            army_org_get_selection_panel_bounds(&x, &y, &right, &bottom);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(slot, army_org_draw_selection_summary, x, y, right, bottom);
            WORK->field_10C6 = 0;
            WORK->menu_phase = 3;
            army_org_push_menu_state(10, 0, 1);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)menu->selected_squad, 8, 0)) {
            case -1:
                if (WORK->squads[WORK->selected_squad].members[WORK->formation_slot] == ARMY_ORG_EMPTY_SLOT) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_play_sound_effect(6);
                    {
                        ArmyOrgActionMenu *current = WORK;
                        current->selected_member = current->squads[current->selected_squad].members[current->formation_slot];
                        current->saved_slot = current->formation_slot;
                        current->field_09A = 1;
                    }
                    army_org_set_direction_cursor(0, 0, 0);
                    WORK->menu_phase++;
                }
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_move_formation_cursor(menu->selected_squad);
            if (army_org_read_menu_direction() < 0) {
                army_org_update_primary_selection(0, 1);
                army_org_update_squad_slot_marker((u8)WORK->selected_squad);
                if (WORK->selected_squad >= 0x80) {
                    WORK->selected_member = ARMY_ORG_EMPTY_SLOT;
                } else {
                    WORK->selected_member = WORK->squads[WORK->selected_squad].members[WORK->formation_slot];
                }
            }
        }
        break;
    case 7:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_member(menu);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK->field_09A = 0;
            army_org_set_direction_cursor(282, 180, 1);
            WORK->menu_phase--;
        } else if (buttons & 0x8000) {
            message = 0;
            if (!army_org_check_formation_action(&message)) {
                if (!message) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_show_message(0x40000 | message);
                }
            } else {
                army_org_play_sound_effect(0);
                army_org_swap_squad_formation_slots(WORK->selected_squad, WORK->saved_slot, WORK->formation_slot);
                WORK->field_09A = 0;
                army_org_set_direction_cursor(282, 180, 1);
                WORK->menu_phase--;
            }
        } else {
            army_org_move_formation_cursor(menu->selected_squad);
        }
        break;
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}
