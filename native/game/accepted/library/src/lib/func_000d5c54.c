#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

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

#define HALF(base, off) (*(u16 *)((base) + (off)))
#define SIGNED_HALF(base, off) (*(s16 *)((base) + (off)))
#define PHASE(base) SIGNED_HALF(base, 0x122)

void func_000d5c54(void)
{
    u8 *menu = g_army_org_workspace;
    s16 phase = PHASE(menu);
    u8 *active;
    ArmyOrgSquad *squad;
    ArmyOrgListCursor *cursor;
    s16 position;
    u16 buttons;

    switch (phase) {
    case 0:
        PHASE(menu)++;
        army_org_show_message(0x50010);
        break;
    case 1: {
            u8 *window_state;
            menu[0x14D] = 2;
            window_state = g_army_org_workspace;
            HALF(menu, 0x136) = 12;
            HALF(window_state, 0x130) = 12;
            func_000BA2C0(0, 3);

            {
                u8 *cursor_state;
                cursor_state = g_army_org_workspace;
                position = SIGNED_HALF(cursor_state, 0x186);
                if (position > 0 && (s16)(position % 2) == 1) {
                    SIGNED_HALF(cursor_state, 0x186) = position - 1;
                }

            }
            PHASE(g_army_org_workspace)++;
        }
        /* fall through */
    case 2:
        army_org_create_selection_panel();
        PHASE(g_army_org_workspace)++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 3:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            if (HALF(menu, 0x18C) < 0x80) {
                D_801939D5 = HALF(menu, 0x18C);
                func_000c4a40(menu + 0x610, 2);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(g_army_org_workspace) = 99;
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)HALF(menu, 0x18C), 8, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                active = g_army_org_workspace;
                squad = &((ArmyOrgWorkspace *)active)->squads[HALF(active, 0x18C)];
                active[0x97] = 1;
                army_org_set_direction_cursor(282, 180, 1);
                cursor = (ArmyOrgListCursor *)(g_army_org_workspace + 0x1BDA);
                cursor->position = squad->field_1E;
                cursor->visible_count = 4;
                cursor->first_visible = 0;
                cursor->last_index = 3;
                army_org_open_animated_window(0x400, 10, army_org_draw_squad_strategy_list, 24, 64, 32, 72, 24, 64, 116, 138);
                {
                    u8 *notice;
                    notice = g_army_org_workspace;
                    PHASE(notice)++;
                    if (notice[0x9E]) {
                        notice[0x9E] = 0;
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
        squad = &((ArmyOrgWorkspace *)menu)->squads[HALF(menu, 0x18C)];
        switch (army_org_handle_list_input((s16 *)(menu + 0x1BDA))) {
        case 1:
            if (HALF(g_army_org_workspace, 0x18C) < 0x80) {
                army_org_play_sound_effect(0);
                g_army_org_workspace[0x60B] = 9;
                squad->field_1E = HALF(menu, 0x1BDA);
            } else {
                army_org_play_sound_effect(7);
            }
            break;
        case 2:
            army_org_play_sound_effect(1);
            army_org_close_window_by_id(0x400);
            g_army_org_workspace[0x97] = 0;
            army_org_set_direction_cursor(0, 0, 0);
            PHASE(g_army_org_workspace)--;
            army_org_push_menu_state(10, 0, 0);
            break;
        case 3:
            if (HALF(g_army_org_workspace, 0x18C) >= 0x80) {
                army_org_play_sound_effect(7);
            } else {
                army_org_play_sound_effect(16);
                army_org_show_message(SIGNED_HALF(menu, 0x1BDA) | 0x180000);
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
