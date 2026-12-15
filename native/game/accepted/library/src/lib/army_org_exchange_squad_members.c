/*
 * Edit two squads in workspace rows 30 and 31 using temporary holding slots.
 * Validate each move, compare the drafts and copy both formations back
 * when the player confirms.
 */
#include "game/army_org_action_menu.h"
#include "game/army_org_window_calls.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"
#include "common/bcopy.h"

#define WORK ARMY_ORG_ACTION_MENU

extern u8 D_801939D5;

void army_org_draw_squad_draft_comparison(s32, s32, u8);
void army_org_draw_formation_member_panel(s32, s32, u8);
void army_org_draw_formation_target_panel(s32, s32, u8);
void army_org_draw_selection_summary(s32, s32, u8);
void army_org_show_message(s32);
void func_000BA2C0(s32, s32);
void guTranslate(void *, float, float, float);
void army_org_create_selection_panel(void);
u16 army_org_update_selection_list_flags(u8, u16, u8);
void army_org_clear_squad_flags(s32, s32);
s32 army_org_check_squad_selection(u8, u16, u8);
void army_org_reset_squad_slots(u16);
void func_000c4a40(void *, s32);
void army_org_update_primary_selection(u8, u8);
u8 *army_org_find_window(s32);
void army_org_transition_window_callback(u8 *, ArmyOrgWindowCallback, s32, s32, s32, s32);
void army_org_get_selection_panel_bounds(s16 *, s16 *, s16 *, s16 *);
void func_000b47fc(s16, s16, s16, s16, s16 *, s16 *, s16 *, s16 *);
void army_org_set_window_start_bounds(u8 *, s32, s32, s32, s32);
void army_org_close_window_by_id(s32);
u8 func_000c1578(u16, u16);
s32 army_org_check_member_selection(u8, u16, u8);
s32 army_org_check_member_move_message(u8 *);
void army_org_swap_workspace_member_slots(u16, u16, u16, u16);
int army_org_get_squad_movement_type(int);
void army_org_open_message_window(s32, s32, s32);
void army_org_refresh_squad(u16);
void army_org_clear_member_flags(s32, s32);
void army_org_reset_menu_after_action(void);
void army_org_move_paired_formation_cursor(s32);

static inline void clear_member_slots(void)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        WORK->member_slots[i] = ARMY_ORG_EMPTY_SLOT;
    }
}

void func_000d60bc(void)
{
    u8 *window;
    s16 bounds[4];
    u8 message;
    u16 buttons;

    switch (WORK->menu_phase) {
    case 0:
        if (ARMY_ORG_WORKSPACE->squad_count < 2) {
            WORK->menu_phase = 99;
            army_org_show_message(0x40067);
        } else {
            WORK->menu_phase++;
            army_org_show_message(0x50020);
        }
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
        position = WORK->list_position;
        if (position > 0 && (s16)(position % 2) == 1) {
            WORK->list_position = position - 1;
        }
        WORK->menu_flags = 0x1001;
        guTranslate(WORK->first_matrix, 52.5f, -12.5f, 0.0f);
        WORK->first_squad = ARMY_ORG_EMPTY_SLOT;
        WORK->menu_phase++;
    }
        /* fall through */
    case 2:
        army_org_create_selection_panel();
        WORK->menu_phase++;
        /* fall through */
    case 3:
        army_org_update_selection_list_flags(1, 9, 0);
        WORK->menu_phase++;
        /* fall through */
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            goto inspect_squad;
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            if (WORK->first_squad != ARMY_ORG_EMPTY_SLOT) {
                WORK->squads[WORK->first_squad].flags &= ~0x80;
            }
            army_org_clear_squad_flags(0x80, 0);
            WORK->menu_phase = 99;
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)WORK->selected_squad, 9, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                WORK->menu_phase++;
                break;
            case 1:
                army_org_show_message(0x40068);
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
        WORK->first_squad = WORK->selected_squad;
        army_org_reset_squad_slots(30);
        bcopy(&WORK->squads[WORK->first_squad], &WORK->squads[30], 0x36);
        WORK->field_097 = 1;
        WORK->squads[WORK->selected_squad].flags |= 0x80;
        WORK->selection_flags |= 0x10;
        WORK->menu_phase++;
        break;
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            u16 squad;
inspect_squad:
            squad = WORK->selected_squad;
            if (squad < 0x80) {
                D_801939D5 = squad;
                func_000c4a40(WORK->preview, 2);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_clear_squad_flags(0x80, 2);
            WORK->field_097 = 0;
            WORK->selection_flags &= ~0x10;
            if (WORK->first_squad != ARMY_ORG_EMPTY_SLOT) {
                WORK->squads[WORK->first_squad].flags &= ~0x80;
            }
            WORK->menu_phase = 4;
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)WORK->selected_squad, 9, 0)) {
            case -1:
                if (WORK->selected_squad == WORK->first_squad) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_play_sound_effect(6);
                    WORK->menu_phase++;
                }
                break;
            case 1:
                army_org_show_message(0x40068);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_update_primary_selection(0, 0);
        }
        break;
    case 7:
        guTranslate(WORK->first_matrix, 20.0f, -32.0f, 0.0f);
        guTranslate(WORK->second_matrix, -52.0f, -12.0f, 0.0f);
        clear_member_slots();
        army_org_reset_squad_slots(31);
        WORK->second_squad = WORK->selected_squad;
        bcopy(&WORK->squads[WORK->second_squad], &WORK->squads[31], 0x36);
        {
            ArmyOrgActionMenu *sel = WORK;
            ArmyOrgActionMenu *flags;

            sel->field_09A = 0;
            flags = WORK;
            sel->selected_squad = 30;
            sel->saved_squad = 30;
            flags->selection_flags |= 0x800;
        }
        window = army_org_find_window(0);
        army_org_transition_window_callback(window, army_org_draw_squad_draft_comparison, 0x8C, 0x18, 0x128, 0x4F);
        *(s16 *)(window + 0xEE) = 19;
        army_org_open_animated_window(0x12, 10, army_org_draw_squad_draft_comparison, 0x18, 0xD8, 0x20, 0xE0, 0x18, 0xA9, 0xB4, 0xE0);
        {
            ArmyOrgActionMenu *flags = WORK;
            ArmyOrgActionMenu *phase;

            flags->field_0A2 = 1;
            phase = WORK;
            flags->menu_flags &= ~8;
            phase->menu_phase++;
        }
        army_org_push_menu_state(10, 0, 0);
        break;
    case 8:
        if (D_800E8100 & 0xC000) {
            army_org_play_sound_effect(1);
            {
                ArmyOrgActionMenu *effect = WORK;
                ArmyOrgActionMenu *cursor;

                effect->field_10B9 = 1;
                cursor = WORK;
                effect->field_182 = 1;
                effect->field_10BC = 777;
                effect->field_10C6 = 1;
                cursor->formation_slot = 4;
            }
            window = army_org_find_window(0x12);
            army_org_transition_window_callback(window, army_org_draw_formation_member_panel, 0x18, 0x14, 0x9A, 0x44);
            *(s16 *)(window + 0xEE) = 0;
            window = army_org_find_window(0x13);
            army_org_transition_window_callback(window, army_org_draw_formation_target_panel, 0xA6, 0x14, 0x128, 0x44);
            {
                ArmyOrgActionMenu *phase = WORK;

                *(s16 *)(window + 0xEE) = 2;
                phase->menu_phase++;
            }
        }
        break;
    case 9:
        WORK->menu_phase++;
        if (WORK->field_09E) {
            WORK->field_09E = 0;
            army_org_show_message(0x50021);
        }
        break;
    case 10:
        buttons = D_800E8100;
        if (buttons & 0x4000) {
            s32 count = 0;
            s32 i;

            for (i = 0; i < 4; i++) {
                if (WORK->member_slots[i] != ARMY_ORG_EMPTY_SLOT) {
                    count++;
                }
            }
            if (count != 0) {
                WORK->menu_phase = 11;
                army_org_show_message(0x4006A);
            } else if (!(WORK->menu_flags & 8)) {
                army_org_play_sound_effect(1);
                WORK->field_10B9 = 0;
                WORK->field_10C6 = 0;
                guTranslate(WORK->first_matrix, 52.5f, -12.5f, 0.0f);
                WORK->selection_flags &= ~0x800;
                window = army_org_find_window(0);
                army_org_get_selection_panel_bounds(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
                army_org_transition_window_callback(window, army_org_draw_selection_summary, bounds[0], bounds[1], bounds[2], bounds[3]);
                window = army_org_find_window(2);
                func_000b47fc(*(s16 *)(window + 0xE), *(s16 *)(window + 0x12), *(s16 *)(window + 0x16), *(s16 *)(window + 0x1A), &bounds[0], &bounds[1], &bounds[2], &bounds[3]);
                army_org_set_window_start_bounds(window, bounds[0], bounds[1], bounds[2], bounds[3]);
                army_org_close_window_by_id(2);
                WORK->menu_phase = 6;
                army_org_push_menu_state(10, 0, 1);
            } else {
                army_org_play_sound_effect(0);
                WORK->menu_phase = 13;
            }
        } else if (buttons & 0x8000) {
            WORK->saved_member = WORK->selected_member = func_000c1578(WORK->selected_squad, WORK->formation_slot);
            switch (army_org_check_member_selection((u8)WORK->selected_member, 0x80, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                {
                    ArmyOrgActionMenu *sel = WORK;
                    ArmyOrgActionMenu *phase;

                    sel->field_09A = 1;
                    phase = WORK;
                    sel->saved_squad = sel->selected_squad;
                    sel->saved_slot = sel->formation_slot;
                    phase->menu_phase = 12;
                }
                break;
            case 8:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_move_paired_formation_cursor(WORK->selected_squad);
        }
        break;
    case 11:
        if (WORK->field_09B) {
            bcopy(&WORK->squads[WORK->first_squad], &WORK->squads[30], 0x36);
            bcopy(&WORK->squads[WORK->second_squad], &WORK->squads[31], 0x36);
            clear_member_slots();
            WORK->menu_flags &= ~8;
        }
        WORK->menu_phase = 10;
        break;
    case 12:
        buttons = D_800E8100;
        if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK->field_09A = 0;
            WORK->menu_phase = 10;
        } else if (buttons & 0x8000) {
            message = 0;
            if (!(u8)army_org_check_member_move_message(&message)) {
                if (!message) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_show_message(message | 0x40000);
                }
            } else {
                army_org_play_sound_effect(0);
                army_org_swap_workspace_member_slots(WORK->saved_squad, WORK->saved_slot, WORK->selected_squad, WORK->formation_slot);
                {
                    ArmyOrgActionMenu *flags = WORK;
                    ArmyOrgActionMenu *phase;

                    flags->field_09A = 0;
                    phase = WORK;
                    flags->menu_flags |= 8;
                    phase->menu_phase = 10;
                }
            }
        } else {
            army_org_move_paired_formation_cursor(WORK->selected_squad);
        }
        break;
    case 13:
        WORK->squads[30].field_1D = army_org_get_squad_movement_type(30);
        WORK->squads[31].field_1D = army_org_get_squad_movement_type(31);
        window = army_org_find_window(2);
        army_org_transition_window_callback(window, army_org_draw_squad_draft_comparison, 0x8C, 0x18, 0x128, 0x4F);
        *(s16 *)(window + 0xEE) = 19;
        window = army_org_find_window(0);
        army_org_transition_window_callback(window, army_org_draw_squad_draft_comparison, 0x18, 0xA9, 0xB4, 0xE0);
        {
            ArmyOrgActionMenu *menu = WORK;

            *(s16 *)(window + 0xEE) = 18;
            menu->field_10B9 = 0;
        }
        WORK->field_10C6 = 0;
        WORK->menu_phase++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 14:
        if (D_800E8100 & 0xC000) {
            army_org_play_sound_effect(6);
            window = army_org_find_window(0x12);
            func_000b47fc(*(s16 *)(window + 0xE), *(s16 *)(window + 0x12), *(s16 *)(window + 0x16), *(s16 *)(window + 0x1A), &bounds[0], &bounds[1], &bounds[2], &bounds[3]);
            army_org_set_window_start_bounds(window, bounds[0], bounds[1], bounds[2], bounds[3]);
            army_org_close_window_by_id(0x12);
            window = army_org_find_window(0x13);
            func_000b47fc(*(s16 *)(window + 0xE), *(s16 *)(window + 0x12), *(s16 *)(window + 0x16), *(s16 *)(window + 0x1A), &bounds[0], &bounds[1], &bounds[2], &bounds[3]);
            army_org_set_window_start_bounds(window, bounds[0], bounds[1], bounds[2], bounds[3]);
            army_org_close_window_by_id(0x13);
            WORK->menu_phase++;
            army_org_open_message_window(0x50022, 1, 0);
        }
        break;
    case 15:
        switch (WORK->field_09B) {
        case 0:
            WORK->field_0A0 |= 0x80;
            WORK->field_10B9 = 0;
            WORK->field_10C6 = 0;
            WORK->menu_phase++;
            army_org_push_menu_state(10, 0, 0);
            break;
        case 1:
            army_org_open_animated_window(0, 10, army_org_draw_formation_member_panel, 0x18, 0x14, 0x20, 0x1C, 0x18, 0x14, 0x9A, 0x44);
            army_org_open_animated_window(2, 10, army_org_draw_formation_target_panel, 0x120, 0x14, 0x128, 0x1C, 0xA6, 0x14, 0x128, 0x44);
            {
                ArmyOrgActionMenu *effect = WORK;
                ArmyOrgActionMenu *phase;

                effect->field_10B9 = 1;
                phase = WORK;
                effect->field_10BC = 777;
                effect->field_10C6 = 1;
                phase->menu_phase = 10;
            }
            army_org_push_menu_state(10, 0, 0);
            break;
        case 2:
            bcopy(&WORK->squads[WORK->first_squad], &WORK->squads[30], 0x36);
            bcopy(&WORK->squads[WORK->second_squad], &WORK->squads[31], 0x36);
            clear_member_slots();
            WORK->menu_flags &= ~8;
            army_org_open_animated_window(0, 10, army_org_draw_formation_member_panel, 0x18, 0x14, 0x20, 0x1C, 0x18, 0x14, 0x9A, 0x44);
            army_org_open_animated_window(2, 10, army_org_draw_formation_target_panel, 0x120, 0x14, 0x128, 0x1C, 0xA6, 0x14, 0x128, 0x44);
            {
                ArmyOrgActionMenu *effect = WORK;
                ArmyOrgActionMenu *phase;

                effect->field_10B9 = 1;
                phase = WORK;
                effect->field_10BC = 777;
                effect->field_10C6 = 1;
                phase->menu_phase = 10;
            }
            army_org_push_menu_state(10, 0, 0);
            break;
        }
        break;
    case 16:
        bcopy(&WORK->squads[30], &WORK->squads[WORK->first_squad], 0x36);
        bcopy(&WORK->squads[31], &WORK->squads[WORK->second_squad], 0x36);
        army_org_refresh_squad(WORK->first_squad);
        army_org_refresh_squad(WORK->second_squad);
        army_org_clear_member_flags(0x80, 2);
        WORK->field_0A0 &= ~0x80;
        WORK->menu_phase = 99;
        break;
    case 99:
        WORK->menu_flags &= ~0x1000;
        army_org_reset_menu_after_action();
        break;
    }
}
