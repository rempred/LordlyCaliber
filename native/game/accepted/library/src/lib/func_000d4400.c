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
void army_org_compact_squad_order(void);
void army_org_compact_legion_order(void);
void army_org_create_selection_panel(void);
s32 army_org_create_window(u16 kind, u8 mode, ArmyOrgWindowCallback draw, s16 x, s16 y, s16 w, s16 h);
void army_org_draw_squad_formation_preview(s32 first, s32 window, u8 alternate);
void army_org_close_window_by_id(s32 id);
s32 army_org_check_squad_selection(u8 squad, u16 checks, u8 mode);
void army_org_update_primary_selection(u8 first, u8 second);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_move_formation_cursor(s32 squad);
s32 army_org_read_menu_direction(void);
void army_org_update_squad_slot_marker(u8 squad);
void func_000c4a40(void *buffer, s32 mode);
void army_org_reset_menu_after_action(void);

u16 army_org_update_selection_list_flags(u8 list, u16 checks, u8 mode);
s32 army_org_find_squad_legion(s32 squad);
u16 army_org_build_independent_squad_list(void);
struct ListMenu;
void army_org_normalize_list_cursor(struct ListMenu *menu);

void army_org_clear_squad_flags(s32 clear, s32 set);
void army_org_refresh_formation_menu_marker(u16 squad);
void army_org_show_member_comparison_panels(void);
void army_org_init_member_removal_cursor(void);
void army_org_draw_selection_summary(s32 first, s32 window, u8 alternate);
u8 *army_org_find_window(s32 id);
void army_org_get_selection_panel_bounds(s16 *x, s16 *y, s16 *right, s16 *bottom);
void army_org_transition_window_callback(u8 *slot, ArmyOrgWindowCallback draw, s32 x, s32 y, s32 right, s32 bottom);
u8 army_org_check_formation_action(u8 *message);
void army_org_apply_squad_member_edit(u16 squad, u16 slot, u16 replacement);
s32 func_000bd26c(s32 legion);
s32 army_org_calc_legion_field_0b(s32 legion);
s32 army_org_count_occupied_formation_slots(u16 squad);
void army_org_reset_squad_slots(u16 squad);
void army_org_trim_legion_to_commander_capacity(u8 *row);
void army_org_build_legion_list(void);

void func_000d4400(void)
{
    u16 buttons;
    s16 left, top, right, bottom;
    u8 message;
    s16 saved_left, saved_top, saved_right, saved_bottom;
    u8 *window;
    u16 legion_id;
    u8 warned;
    ArmyOrgLegion *legion;

    switch (PHASE(WORK)) {
    case 0:
        PHASE(WORK)++;
        army_org_show_message(0x5000C);
        break;
    case 1: {
        u8 *menu = WORK;
        u8 *active;
        s16 position;

        menu[0x14D] = 2;
        active = WORK;
        H(menu, 0x136) = 12;
        H(active, 0x130) = 12;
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
        army_org_push_menu_state(10, 0, 0);
        break;
    case 3:
        army_org_update_selection_list_flags(1, 9, 0);
        PHASE(WORK)++;
        break;
    case 4: {
        u8 *menu;
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            menu = WORK;
            if (H(menu, 0x18C) < 0x80) {
                D_801939D5 = H(menu, 0x18C);
                func_000c4a40(menu + 0x610, 2);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_clear_squad_flags(0x80, 2);
            army_org_close_window_by_id(0x12);
            PHASE(WORK) = 99;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)H(WORK, 0x18C), 9, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                if (WORK[0x9E]) {
                    WORK[0x9E] = 0;
                    army_org_show_message(0x50002);
                }
                break;
            case 1:
                army_org_show_message(0x40056);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_update_primary_selection(0, 0);
        }
        break;
    }
    case 5: {
        u8 *active = WORK, *input, *effect;

        active[0x9C] = 1;
        input = WORK;
        H(active, 0x19A) = 4;
        input[0x9A] = 1;
        H(WORK, 0xA4) |= 0x200;
        army_org_set_direction_cursor(282, 180, 1);
        effect = WORK;
        effect[0x10B9] = 2;
        effect = WORK;
        *(s32 *)(effect + 0x10BC) = 777;
        H(effect, 0x10C6) = 1;
        army_org_refresh_formation_menu_marker(H(effect, 0x18C));
        WORK[0xA2] = 1;
        army_org_show_member_comparison_panels();
        *(void (**)(void))(WORK + 0x128) = army_org_init_member_removal_cursor;
        PHASE(WORK)++;
        army_org_push_menu_state(10, 0, 2);
        break;
    }
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            func_000c4a40(WORK + 0x610, 10);
            army_org_push_menu_state(13, 1, 0);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK[0x9A] = 0;
            army_org_set_direction_cursor(0, 0, 0);
            H(WORK, 0x10C6) = 0;
            WORK[0x14D] = 2;
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&left, &top, &right, &bottom);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, left, top, right, bottom);
            H(WORK, 0x182) = 3;
            PHASE(WORK) = 3;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection(H(WORK, 0x18C), 9, 0)) {
            case -1:
                message = 0;
                if (!army_org_check_formation_action(&message)) {
                    if (message) {
                        army_org_show_message(message | 0x40000);
                    } else {
                        army_org_play_sound_effect(7);
                    }
                } else {
                    PHASE(WORK)++;
                }
                break;
            case 1:
                army_org_show_message(0x40056);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_move_formation_cursor(H(WORK, 0x18C));
            if (army_org_read_menu_direction() < 0) {
                army_org_update_primary_selection(0, 1);
                army_org_update_squad_slot_marker(H(WORK, 0x18C));
                if (H(WORK, 0x18C) >= 0x80) {
                    H(WORK, 0x18A) = ARMY_ORG_EMPTY_SLOT;
                } else {
                    H(WORK, 0x18A) = MEMBER(WORK);
                }
            }
        }
        break;

    case 7: {
        u8 *menu = WORK;
        u16 squad = H(menu, 0x18C);
        ArmyOrgSquad *row = &((ArmyOrgWorkspace *)menu)->squads[squad];
        u8 leader = row->members[row->leader];
        u8 member = row->members[H(menu, 0x19A)];

        warned = 0;
        if (leader == member) {
            if (row->flags & 8) {
                u8 assigned_legion = (u8)army_org_find_squad_legion((u8)squad);
                if (ARMY_ORG_WORKSPACE->legions[assigned_legion].squads[0] == H(WORK, 0x18C)) {
                    PHASE(WORK)++;
                    army_org_show_message(0x4002B);
                    warned++;
                }
            }
            if (!warned) {
                PHASE(WORK)++;
                army_org_show_message(0x4002C);
            }
        } else {
            if (member >= 100 && (u8)army_org_is_legion_commander_squad((u8)squad)) {
                u8 *current = WORK;
                u8 count = ((ArmyOrgWorkspace *)current)->legions[(u8)army_org_find_squad_legion((u8)H(current, 0x18C))].count;
                if (count == army_org_count_squad_soldier_slots(H(WORK, 0x18C)) + 1) {
                    PHASE(WORK)++;
                    army_org_show_message(0x40054);
                    break;
                }
            }
            army_org_play_sound_effect(0);
            legion_id = 0;
            warned = 0;
            if (SQUAD(WORK).flags & 8) {
                warned++;
                legion_id = (u8)army_org_find_squad_legion((u8)H(WORK, 0x18C));
            }
            army_org_apply_squad_member_edit(H(WORK, 0x18C), H(WORK, 0x19A), 0);
            if (warned) {
                ArmyOrgLegion *legion;
                legion = &ARMY_ORG_WORKSPACE->legions[legion_id];
                legion->field_0A = func_000bd26c(legion_id);
                legion->field_0B = army_org_calc_legion_field_0b(legion_id);
                legion->capacity = army_org_count_squad_soldier_slots(legion->squads[0]) + 1;
            }
            if (!army_org_count_occupied_formation_slots(H(WORK, 0x18C))) {
                army_org_reset_squad_slots(H(WORK, 0x18C));
                army_org_build_independent_squad_list();
                army_org_normalize_list_cursor((struct ListMenu *)(WORK + 0x134));
                WORK[0x9A] = 0;
                H(WORK, 0x10C6) = 0;
                PHASE(WORK) = 3;
            } else {
                PHASE(WORK)--;
            }
        }
        break;
    }
    case 8:
        if (!WORK[0x9B]) {
            u8 *menu;
            army_org_apply_squad_member_edit(H(WORK, 0x18C), H(WORK, 0x19A), 0);
            if (army_org_count_occupied_formation_slots(H(WORK, 0x18C)) && (u8)army_org_is_legion_commander_squad((u8)H(WORK, 0x18C))) {
                legion_id = (u8)army_org_find_squad_legion((u8)H(WORK, 0x18C));
                legion = &ARMY_ORG_WORKSPACE->legions[legion_id];
                if (army_org_count_squad_soldier_slots(H(WORK, 0x18C)) + 1 < legion->count) {
                    legion->capacity = army_org_count_squad_soldier_slots(H(WORK, 0x18C)) + 1;
                    army_org_trim_legion_to_commander_capacity((u8 *)legion);
                    legion->field_0A = func_000bd26c(legion_id);
                    legion->field_0B = army_org_calc_legion_field_0b(legion_id);
                    army_org_build_independent_squad_list();
                }
            }
            army_org_compact_squad_order();
            army_org_compact_legion_order();
            army_org_build_legion_list();
            army_org_build_independent_squad_list();
            army_org_normalize_list_cursor((struct ListMenu *)(WORK + 0x134));
            {
                u8 *display, *current;
                u16 top;

                menu = WORK;
                top = H(menu, 0x13A);
                menu[0x9A] = 0;
                display = WORK;
                H(menu, 0x184) = top;
                display[0x14D] = 2;
                current = WORK;
                H(display, 0x10C6) = 0;
                H(current, 0x130) = 12;
                current[0x97] = 1;
            }
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&saved_left, &saved_top, &saved_right, &saved_bottom);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, saved_left, saved_top, saved_right, saved_bottom);
            army_org_set_direction_cursor(0, 0, 0);
            PHASE(WORK) = 3;
            army_org_push_menu_state(10, 0, 0);
        } else {
            PHASE(WORK) = 6;
        }
        break;
    case 99:
        H(WORK, 0xA4) &= ~0x200;
        army_org_reset_menu_after_action();
        break;
    }
}

