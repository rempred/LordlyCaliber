/*
 * Open the four strategy choices for the selected squad.
 * Start the cursor on the current strategy and save the confirmed row.
 */
#include "game/army_org_action_menu.h"
#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK ARMY_ORG_ACTION_MENU

extern u8 D_801939D5;
void army_org_update_default_selection(void);
void army_org_update_primary_selection(u8 first, u8 second);
s32 army_org_read_menu_direction(void);
void army_org_show_message_at(s32 message, u8 mode);
void army_org_show_message(s32 message);
void army_org_reset_menu_after_action(void);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_create_selection_panel(void);
void army_org_close_window_by_id(s32 id);
void army_org_draw_squad_strategy_list(s32 first, s32 window, u8 alternate);
s32 army_org_open_animated_window(u16 kind, u8 mode, ArmyOrgWindowCallback draw, s16 x, s16 y, s16 w, s16 h, s16 tx, s16 ty, s16 tw, s16 th);
void func_000BA2C0(s32 type, s32 mode);
s32 army_org_check_squad_selection(u8 squad, u16 checks, u8 mode);
void func_000c4a40(void *buffer, s32 mode);
u16 army_org_handle_list_input(s16 *selection);

void func_000d5c54(void)
{
    ArmyOrgActionMenu *menu = WORK;
    s16 phase = menu->menu_phase;
    ArmyOrgActionMenu *active;
    ArmyOrgSquad *squad;
    ArmyOrgListCursor *cursor;
    s16 position;
    u16 buttons;

    switch (phase) {
    case 0:
        menu->menu_phase++;
        army_org_show_message(0x50010);
        break;
    case 1: {
            ArmyOrgActionMenu *window_state;
            menu->field_14D = 2;
            window_state = WORK;
            menu->field_136 = 12;
            window_state->selection_flags = 12;
            func_000BA2C0(0, 3);

            {
                ArmyOrgActionMenu *cursor_state;
                cursor_state = WORK;
                position = cursor_state->list_position;
                if (position > 0 && (s16)(position % 2) == 1) {
                    cursor_state->list_position = position - 1;
                }

            }
            WORK->menu_phase++;
        }
        /* fall through */
    case 2:
        army_org_create_selection_panel();
        WORK->menu_phase++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 3:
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
            WORK->menu_phase = 99;
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)menu->selected_squad, 8, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                active = WORK;
                squad = &((ArmyOrgWorkspace *)active)->squads[active->selected_squad];
                active->field_097 = 1;
                army_org_set_direction_cursor(282, 180, 1);
                cursor = &WORK->stock;
                cursor->position = squad->field_1E;
                cursor->visible_count = 4;
                cursor->first_visible = 0;
                cursor->last_index = 3;
                army_org_open_animated_window(0x400, 10, army_org_draw_squad_strategy_list, 24, 64, 32, 72, 24, 64, 116, 138);
                {
                    ArmyOrgActionMenu *notice;
                    notice = WORK;
                    notice->menu_phase++;
                    if (notice->field_09E) {
                        notice->field_09E = 0;
                        army_org_show_message_at(0x50029, 1);
                    } else {
                        army_org_push_menu_state(10, 0, 0);
                    }

                }
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 4:
        squad = &menu->squads[menu->selected_squad];
        switch (army_org_handle_list_input(&menu->stock.position)) {
        case 1:
            if (WORK->selected_squad < 0x80) {
                army_org_play_sound_effect(0);
                WORK->field_60B = 9;
                squad->field_1E = (u16)menu->stock.position;
            } else {
                army_org_play_sound_effect(7);
            }
            break;
        case 2:
            army_org_play_sound_effect(1);
            army_org_close_window_by_id(0x400);
            WORK->field_097 = 0;
            army_org_set_direction_cursor(0, 0, 0);
            WORK->menu_phase--;
            army_org_push_menu_state(10, 0, 0);
            break;
        case 3:
            if (WORK->selected_squad >= 0x80) {
                army_org_play_sound_effect(7);
            } else {
                army_org_play_sound_effect(16);
                army_org_show_message(menu->stock.position | 0x180000);
            }
            break;
        default:
            if (army_org_read_menu_direction() < 0) {
                army_org_update_primary_selection(0, 1);
            }
        }
        break;
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}
