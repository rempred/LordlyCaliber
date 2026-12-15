/*
 * Select a squad formation cell and remove its occupant.
 * Check for leader removal and reduced commander capacity before updating
 * the squad and trimming any excess legion slots.
 */
#include "game/army_org_action_menu.h"
#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK ARMY_ORG_ACTION_MENU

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

    switch (WORK->menu_phase) {
    case 0:
        WORK->menu_phase++;
        army_org_show_message(0x5000C);
        break;
    case 1: {
        ArmyOrgActionMenu *menu = WORK;
        ArmyOrgActionMenu *active;
        s16 position;

        menu->field_14D = 2;
        active = WORK;
        menu->field_136 = 12;
        active->selection_flags = 12;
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
        army_org_push_menu_state(10, 0, 0);
        break;
    case 3:
        army_org_update_selection_list_flags(1, 9, 0);
        WORK->menu_phase++;
        break;
    case 4: {
        ArmyOrgActionMenu *menu;
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            menu = WORK;
            if (menu->selected_squad < 0x80) {
                D_801939D5 = menu->selected_squad;
                func_000c4a40(menu->preview, 2);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_clear_squad_flags(0x80, 2);
            army_org_close_window_by_id(0x12);
            WORK->menu_phase = 99;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)WORK->selected_squad, 9, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                WORK->menu_phase++;
                if (WORK->field_09E) {
                    WORK->field_09E = 0;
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
        ArmyOrgActionMenu *active = WORK, *input, *effect;

        active->field_09C = 1;
        input = WORK;
        active->formation_slot = 4;
        input->field_09A = 1;
        WORK->menu_flags |= 0x200;
        army_org_set_direction_cursor(282, 180, 1);
        effect = WORK;
        effect->field_10B9 = 2;
        effect = WORK;
        effect->field_10BC = 777;
        effect->field_10C6 = 1;
        army_org_refresh_formation_menu_marker(effect->selected_squad);
        WORK->field_0A2 = 1;
        army_org_show_member_comparison_panels();
        WORK->on_select = army_org_init_member_removal_cursor;
        WORK->menu_phase++;
        army_org_push_menu_state(10, 0, 2);
        break;
    }
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            func_000c4a40(WORK->preview, 10);
            army_org_push_menu_state(13, 1, 0);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK->field_09A = 0;
            army_org_set_direction_cursor(0, 0, 0);
            WORK->field_10C6 = 0;
            WORK->field_14D = 2;
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&left, &top, &right, &bottom);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, left, top, right, bottom);
            WORK->field_182 = 3;
            WORK->menu_phase = 3;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection(WORK->selected_squad, 9, 0)) {
            case -1:
                message = 0;
                if (!army_org_check_formation_action(&message)) {
                    if (message) {
                        army_org_show_message(message | 0x40000);
                    } else {
                        army_org_play_sound_effect(7);
                    }
                } else {
                    WORK->menu_phase++;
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
            army_org_move_formation_cursor(WORK->selected_squad);
            if (army_org_read_menu_direction() < 0) {
                army_org_update_primary_selection(0, 1);
                army_org_update_squad_slot_marker(WORK->selected_squad);
                if (WORK->selected_squad >= 0x80) {
                    WORK->selected_member = ARMY_ORG_EMPTY_SLOT;
                } else {
                    WORK->selected_member = WORK->squads[WORK->selected_squad].members[WORK->formation_slot];
                }
            }
        }
        break;

    case 7: {
        ArmyOrgActionMenu *menu = WORK;
        u16 squad = menu->selected_squad;
        ArmyOrgSquad *row = &menu->squads[squad];
        u8 leader = row->members[row->leader];
        u8 member = row->members[menu->formation_slot];

        warned = 0;
        if (leader == member) {
            if (row->flags & 8) {
                u8 assigned_legion = (u8)army_org_find_squad_legion((u8)squad);
                if (ARMY_ORG_WORKSPACE->legions[assigned_legion].squads[0] == WORK->selected_squad) {
                    WORK->menu_phase++;
                    army_org_show_message(0x4002B);
                    warned++;
                }
            }
            if (!warned) {
                WORK->menu_phase++;
                army_org_show_message(0x4002C);
            }
        } else {
            if (member >= 100 && (u8)army_org_is_legion_commander_squad((u8)squad)) {
                ArmyOrgActionMenu *current = WORK;
                u8 count = ((ArmyOrgWorkspace *)current)->legions[(u8)army_org_find_squad_legion((u8)current->selected_squad)].count;
                if (count == army_org_count_squad_soldier_slots(WORK->selected_squad) + 1) {
                    WORK->menu_phase++;
                    army_org_show_message(0x40054);
                    break;
                }
            }
            army_org_play_sound_effect(0);
            legion_id = 0;
            warned = 0;
            if (WORK->squads[WORK->selected_squad].flags & 8) {
                warned++;
                legion_id = (u8)army_org_find_squad_legion((u8)WORK->selected_squad);
            }
            army_org_apply_squad_member_edit(WORK->selected_squad, WORK->formation_slot, 0);
            if (warned) {
                ArmyOrgLegion *legion;
                legion = &ARMY_ORG_WORKSPACE->legions[legion_id];
                legion->field_0A = func_000bd26c(legion_id);
                legion->field_0B = army_org_calc_legion_field_0b(legion_id);
                legion->capacity = army_org_count_squad_soldier_slots(legion->squads[0]) + 1;
            }
            if (!army_org_count_occupied_formation_slots(WORK->selected_squad)) {
                army_org_reset_squad_slots(WORK->selected_squad);
                army_org_build_independent_squad_list();
                army_org_normalize_list_cursor((struct ListMenu *)((u8 *)WORK + 0x134));
                WORK->field_09A = 0;
                WORK->field_10C6 = 0;
                WORK->menu_phase = 3;
            } else {
                WORK->menu_phase--;
            }
        }
        break;
    }
    case 8:
        if (!WORK->field_09B) {
            ArmyOrgActionMenu *menu;
            army_org_apply_squad_member_edit(WORK->selected_squad, WORK->formation_slot, 0);
            if (army_org_count_occupied_formation_slots(WORK->selected_squad) && (u8)army_org_is_legion_commander_squad((u8)WORK->selected_squad)) {
                legion_id = (u8)army_org_find_squad_legion((u8)WORK->selected_squad);
                legion = &ARMY_ORG_WORKSPACE->legions[legion_id];
                if (army_org_count_squad_soldier_slots(WORK->selected_squad) + 1 < legion->count) {
                    legion->capacity = army_org_count_squad_soldier_slots(WORK->selected_squad) + 1;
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
            army_org_normalize_list_cursor((struct ListMenu *)((u8 *)WORK + 0x134));
            {
                ArmyOrgActionMenu *display, *current;
                u16 top;

                menu = WORK;
                top = menu->field_13A;
                menu->field_09A = 0;
                display = WORK;
                menu->field_184 = top;
                display->field_14D = 2;
                current = WORK;
                display->field_10C6 = 0;
                current->selection_flags = 12;
                current->field_097 = 1;
            }
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&saved_left, &saved_top, &saved_right, &saved_bottom);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, saved_left, saved_top, saved_right, saved_bottom);
            army_org_set_direction_cursor(0, 0, 0);
            WORK->menu_phase = 3;
            army_org_push_menu_state(10, 0, 0);
        } else {
            WORK->menu_phase = 6;
        }
        break;
    case 99:
        WORK->menu_flags &= ~0x200;
        army_org_reset_menu_after_action();
        break;
    }
}
