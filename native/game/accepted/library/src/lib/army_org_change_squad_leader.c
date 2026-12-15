/*
 * Choose a new squad leader from occupied formation cells.
 * For a commander squad, prompt before a leadership change that would
 * disband the legion.
 */
#include "game/army_org_action_menu.h"
#include "game/army_org_window.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"
#include "game/character_record.h"

#define WORK ARMY_ORG_ACTION_MENU

extern u8 D_801939D5;
void army_org_show_message(s32 message);
void func_000BA2C0(s32 type, s32 mode);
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

extern u8 D_801939D4;
u16 army_org_update_selection_list_flags(u8 mode, u16 position, u8 duration);
void army_org_update_default_selection(void);
void army_org_clear_member_flags(s32 clear, s32 set);
s32 army_org_check_member_selection(u8 member, u16 checks, u8 mode);
s32 army_org_find_squad_legion(s32 squad);
u8 class_get_leadership(s32 primary, s32 secondary);
void army_org_set_squad_leader_slot(u16 squad, u16 slot);
void army_org_disband_legion(u16 legion);
u16 army_org_build_independent_squad_list(void);
struct ListMenu;
void army_org_normalize_list_cursor(struct ListMenu *menu);

void func_000d4e08(void)
{
    u16 buttons;
    u16 selection;

    switch (WORK->menu_phase) {
    case 0:
        WORK->menu_phase++;
        army_org_show_message(0x5000D);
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
        /* fall through */
    case 3:
        army_org_update_selection_list_flags(1, 19, 0);
        WORK->menu_phase++;
        army_org_push_menu_state(10, 0, 0);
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
            army_org_close_window_by_id(0x12);
            WORK->menu_phase = 99;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection((u8)WORK->selected_squad, 0x1B, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                WORK->menu_phase++;
                if (WORK->field_09E) {
                    WORK->field_09E = 0;
                    army_org_show_message(0x50000);
                }
                break;
            case 2:
                army_org_show_message(0x4001D);
                break;
            case 1:
                army_org_show_message(0x40074);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    }
    case 5: {
        ArmyOrgActionMenu *menu = WORK, *effect, *current;

        menu->field_09A = 1;
        effect = WORK;
        menu->field_182 = 6;
        menu->menu_flags = 4;
        effect->field_10B9 = 5;
        current = WORK;
        effect->field_10BC = 777;
        effect->field_10C6 = 1;
        current->formation_slot = 4;
        army_org_update_selection_list_flags(0, 320, 5);
        army_org_set_direction_cursor(282, 180, 1);
        WORK->menu_phase++;
        break;
    }
    case 6: {
        ArmyOrgActionMenu *menu;
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            menu = WORK;
            if (menu->selected_squad < 0x80) {
                s16 selected = menu->squads[menu->selected_squad].members[menu->formation_slot];
                menu->selected_member = selected;
                if (selected != ARMY_ORG_EMPTY_SLOT) {
                    D_801939D4 = selected;
                    func_000c4a40(menu->preview, 0);
                    army_org_push_menu_state(13, 1, 0);
                    break;
                }
            }
            army_org_play_sound_effect(7);
        } else if (buttons & 0x4000) {
            ArmyOrgActionMenu *cursor, *current;
            army_org_play_sound_effect(1);
            army_org_clear_member_flags(0x80, 2);
            current = WORK;
            current->field_09A = 0;
            cursor = WORK;
            current->field_182 = 3;
            current->menu_flags = 0;
            cursor->field_14D = 2;
            WORK->field_10C6 = 0;
            army_org_set_direction_cursor(0, 0, 0);
            WORK->menu_phase = 4;
            army_org_push_menu_state(10, 0, 0);
        } else if (buttons & 0x8000) {
            selection = (u8)WORK->selected_squad;
            switch (army_org_check_squad_selection(selection, 0x1B, 2)) {
            case -1:
                switch (army_org_check_member_selection(ARMY_ORG_WORKSPACE->squads[(u8)selection].members[WORK->formation_slot], 0x1C0, 5)) {
                case -1:
                    WORK->menu_phase++;
                    break;
                case 7:
                case 9:
                    army_org_show_message(0x4000F);
                    break;
                case 11:
                    army_org_show_message(0x40078);
                    break;
                case 8:
                    army_org_play_sound_effect(7);
                    break;
                case 10:
                    army_org_show_message(0x40074);
                    break;
                }
                break;
            case 2:
                army_org_show_message(0x4001D);
                break;
            case 1:
                army_org_show_message(0x40074);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            case 5:
                army_org_show_message(0x40077);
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
    }
    case 7: {
        u8 squad;
        ArmyOrgActionMenu *menu = WORK;
        ArmyOrgWorkspace *army = (ArmyOrgWorkspace *)menu;
        ArmyOrgSquad *row;
        u16 slot;
        u8 attributes;

        squad = (u8)menu->selected_squad;
        slot = menu->formation_slot;
        selection = army->squads[squad].members[slot];
        row = &army->squads[squad];
        attributes = row->flags;
        if ((attributes & 8) &&
            army->legions[(u8)army_org_find_squad_legion(squad)].squads[0] == squad &&
            class_get_leadership(g_player_character_records[selection].record.primary_class_id,
                                 g_player_character_records[selection].record.secondary_class_id) != 2) {
            WORK->menu_phase++;
            army_org_show_message(0x4002A);
        } else {
            army_org_play_sound_effect(0);
            army_org_set_squad_leader_slot(WORK->selected_squad, WORK->formation_slot);
            WORK->menu_phase--;
        }
        break;
    }
    case 8: {
        ArmyOrgActionMenu *menu = WORK;
        if (!menu->field_09B) {
            army_org_set_squad_leader_slot(menu->selected_squad, menu->formation_slot);
            army_org_disband_legion(WORK->selected_legion);
            army_org_build_independent_squad_list();
            army_org_clear_member_flags(0x80, 2);
            {
                ArmyOrgActionMenu *display = WORK;
                ArmyOrgActionMenu *mode;
                display->field_09A = 0;
                mode = WORK;
                selection = 3;
                display->field_182 = selection;
                mode->field_14D = 2;
            }
            WORK->field_10C6 = 0;
            army_org_normalize_list_cursor((struct ListMenu *)((u8 *)WORK + 0x134));
            army_org_set_direction_cursor(0, 0, 0);
            WORK->menu_phase = selection;
        } else {
            menu->menu_phase = 6;
        }
        break;
    }
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}
