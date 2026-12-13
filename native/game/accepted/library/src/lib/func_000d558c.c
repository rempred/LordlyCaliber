#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, offset) (*(u16 *)((base) + (offset)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define SQUAD(base) (((ArmyOrgWorkspace *)(base))->squads[H(base, 0x18C)])
#define MEMBER(base) (SQUAD(base).members[H(base, 0x19A)])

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

static inline void inspect_member(u8 *menu)
{
    if (H(menu, 0x18C) >= 0x80) {
        army_org_play_sound_effect(7);
    } else {
        func_000c4a40(menu + 0x610, 10);
        army_org_push_menu_state(13, 1, 0);
    }
}

void func_000d558c(void)
{
    u8 *menu = WORK;
    s16 phase = PHASE(menu);
    s16 x, y, right, bottom;
    u8 message;
    u16 buttons;
    switch (phase) {
    case 0:
        PHASE(menu)++;
        army_org_show_message(0x5000E);
        break;
    case 1: {
        u8 *active;
        s16 position;
        menu[0x14D] = 2;
        active = WORK;
        H(menu, 0x136) = 12;
        H(active, 0x130) = 12;
        H(active, 0xA4) |= 0x1000;
        func_000BA2C0(0, 3);
        {
            u8 *cursor;
            cursor = WORK;
            position = H(cursor, 0x186);
            if (position > 0 && (s16)(position % 2) == 1) {
                H(cursor, 0x186) = position - 1;
            }
        }
        WORK[0x97] = 1;
        PHASE(WORK)++;
    }
        /* fall through */
    case 2:
        army_org_create_selection_panel();
        army_org_create_window(0x12, 10, army_org_draw_squad_formation_preview, 24, 169, 180, 224);
        PHASE(WORK)++;
        /* fall through */
    case 3:
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            if (H(menu, 0x18C) < 0x80) {
                D_801939D5 = H(menu, 0x18C);
                func_000c4a40(menu + 0x610, 2);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            H(WORK, 0xA4) &= ~0x1000;
            army_org_close_window_by_id(0x12);
            PHASE(WORK) = 99;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)H(menu, 0x18C), 8, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                if (WORK[0x9E]) {
                    WORK[0x9E] = 0;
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
        WORK[0x9A] = 0;
        H(WORK, 0x19A) = 4;
        H(WORK, 0x18A) = MEMBER(WORK);
        army_org_set_direction_cursor(282, 180, 1);
        {
            u8 *effect = WORK;
            u8 *display;
            u8 enabled = 1;
            effect[0x10B9] = enabled;
            display = WORK;
            *(s32 *)(effect + 0x10BC) = 777;
            H(effect, 0x10C6) = 1;
            display[0x10B8] = 0;
            WORK[0xA2] = enabled;
        }
        army_org_show_member_comparison_panels();
        PHASE(WORK)++;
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
            WORK[0x14D] = 2;
            army_org_set_direction_cursor(0, 0, 0);
            army_org_get_selection_panel_bounds(&x, &y, &right, &bottom);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(slot, army_org_draw_selection_summary, x, y, right, bottom);
            H(WORK, 0x10C6) = 0;
            PHASE(WORK) = 3;
            army_org_push_menu_state(10, 0, 1);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)H(menu, 0x18C), 8, 0)) {
            case -1:
                if (MEMBER(WORK) == ARMY_ORG_EMPTY_SLOT) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_play_sound_effect(6);
                    {
                        u8 *current = WORK;
                        H(current, 0x18A) = MEMBER(current);
                        H(current, 0x19C) = H(current, 0x19A);
                        current[0x9A] = 1;
                    }
                    army_org_set_direction_cursor(0, 0, 0);
                    PHASE(WORK)++;
                }
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_move_formation_cursor(H(menu, 0x18C));
            if (army_org_read_menu_direction() < 0) {
                army_org_update_primary_selection(0, 1);
                army_org_update_squad_slot_marker((u8)H(WORK, 0x18C));
                if (H(WORK, 0x18C) >= 0x80) {
                    H(WORK, 0x18A) = ARMY_ORG_EMPTY_SLOT;
                } else {
                    H(WORK, 0x18A) = MEMBER(WORK);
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
            WORK[0x9A] = 0;
            army_org_set_direction_cursor(282, 180, 1);
            PHASE(WORK)--;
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
                army_org_swap_squad_formation_slots(H(WORK, 0x18C), H(WORK, 0x19C), H(WORK, 0x19A));
                WORK[0x9A] = 0;
                army_org_set_direction_cursor(282, 180, 1);
                PHASE(WORK)--;
            }
        } else {
            army_org_move_formation_cursor(H(menu, 0x18C));
        }
        break;
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}
