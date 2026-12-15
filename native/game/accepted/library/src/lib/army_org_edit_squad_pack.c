/*
 * Manage the inventory and pack cursors for a selected squad.
 * Assign, replace or remove items and update the assigned counts in stock.
 */
#include "game/army_org_action_menu.h"
#include "game/army_org_inventory_menu.h"
#include "game/menu_cursor_stack.h"

#define WORK ARMY_ORG_ACTION_MENU

extern u8 D_801939D5;
void army_org_show_message(s32 message);
void func_000BA2C0(s32 type, s32 mode);
u16 army_org_build_squad_pack_item_list(void);
void army_org_create_selection_panel(void);
u16 army_org_update_selection_list_flags(u8 list, u16 checks, u8 mode);
void func_000c4a40(void *buffer, s32 mode);
void army_org_clear_squad_flags(s32 clear, s32 set);
s32 army_org_check_squad_selection(u8 squad, u16 checks, u8 mode);
void army_org_update_default_selection(void);
void func_000d79a0(u16 squad);
void army_org_set_direction_cursor(s16 x, s16 y, s8 active);
void army_org_show_message_at(s32 message, u8 kind);
void army_org_close_window_by_id(s32 id);
s32 army_org_read_menu_direction(void);
void army_org_update_primary_selection(u8 first, u8 second);
s32 inventory_find_item_index(s32 item);
s32 army_org_move_secondary_list_cursor(ArmyOrgListCursor *cursor);
u8 *army_org_find_window(s32 id);

void func_000d70a0(void)
{
    ArmyOrgActionMenu *menu;
    u16 buttons, action, previous_squad, item;
    u8 allowed;
    ScenarioInventory *entry;

    switch (WORK->menu_phase) {
    case 0:
        if (!army_org_build_squad_pack_item_list()) {
            WORK->menu_phase = 99;
            army_org_show_message(0x40013);
        } else {
            WORK->menu_phase++;
            army_org_show_message(0x50011);
        }
        break;
    case 1: {
        ArmyOrgActionMenu *view;
        ArmyOrgActionMenu *active;
        ArmyOrgActionMenu *current;
        ArmyOrgActionMenu *phase_menu;
        s16 position;

        view = WORK;
        view->field_14D = 2;
        active = WORK;
        view->field_136 = 12;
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
        current = WORK;
        current->field_09C = 1;
        phase_menu = WORK;
        current->menu_flags = 2;
        phase_menu->menu_phase++;
    }
        /* fall through */
    case 2:
        army_org_create_selection_panel();
        WORK->menu_phase++;
        /* fall through */
    case 3:
        WORK->field_09A = 0;
        army_org_update_selection_list_flags(1, 9, 0);
        WORK->menu_phase++;
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            ArmyOrgActionMenu *menu = WORK;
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
            WORK->menu_phase = 8;
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection(WORK->selected_squad, 9, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                WORK->menu_phase++;
                break;
            case 1:
                army_org_show_message(0x40057);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 5: {
        ArmyOrgActionMenu *menu, *cursor, *display;

        func_000d79a0(WORK->selected_squad);
        menu = WORK;
        menu->stock.first_visible = 0;
        menu->stock.position = 0;
        menu->stock.visible_count = 6;
        {
            u16 count = army_org_build_squad_pack_item_list();

            cursor = WORK;
            menu->stock.last_index = count;
        }
        menu->pack.first_visible = 0;
        menu->pack.position = 0;
        menu->pack.visible_count = 5;
        menu->pack.last_index = cursor->squads[cursor->selected_squad].item_count - 1;
        cursor->field_099 = 1;
        display = WORK;
        cursor->formation_slot = 8;
        display->field_609 = 0;
        army_org_set_direction_cursor(282, 180, 1);
        WORK->field_09A = 0;
        WORK->menu_phase++;
        if (WORK->field_09E) {
            WORK->field_09E = 0;
            army_org_show_message_at(0x5002A, 1);
        } else {
            army_org_push_menu_state(10, 0, 0);
        }
        break;
    }
    case 6:
        menu = WORK;
        action = army_org_handle_list_input(&menu->stock.position);
        switch (action) {
        case 1:
            switch (army_org_check_squad_selection(WORK->selected_squad, 9, 0)) {
            case -1:
                allowed = 0;
                if (menu->stock.position == menu->stock.last_index) {
                    allowed++;
                } else {
                    entry = &g_item_inventory[ROW_INDEX(WORK, menu->stock.position)];
                    if (entry->field02 < entry->field03) {
                        allowed++;
                    } else {
                        army_org_show_message(0x40058);
                    }
                }
                if (allowed) {
                    army_org_play_sound_effect(6);
                    WORK->field_1E22 = 1;
                    army_org_set_direction_cursor(282, 128, 1);
                    WORK->field_09A++;
                    WORK->menu_phase++;
                } else if (WORK->menu_phase == 6) {
                    army_org_play_sound_effect(7);
                }
                break;
            case 1:
                army_org_show_message(0x40057);
                break;
            case 4:
                army_org_play_sound_effect(7);
                break;
            }
            break;
        case 2: {
            ArmyOrgActionMenu *menu;
            army_org_play_sound_effect(8);
            army_org_close_window_by_id(0x400);
            army_org_close_window_by_id(0x800);
            WORK->field_099 = 0;
            menu = WORK;
            menu->field_5F0 = menu->field_5F4 = 0.0f;
            menu->field_09A = 0;
            army_org_set_direction_cursor(30, 180, 0);
            WORK->menu_phase = 2;
            army_org_push_menu_state(10, 0, 0);
            break;
        }
        case 3:
            army_org_play_sound_effect(16);
            if (menu->stock.position == menu->stock.last_index) {
                army_org_show_message(0x140000);
            } else {
                army_org_show_message(g_item_inventory[ROW_INDEX(WORK, menu->stock.position)].field00 | 0x140000);
            }
            break;
        default:
            if (army_org_read_menu_direction() < 0) {
                previous_squad = WORK->selected_squad;
                army_org_update_primary_selection(0, 1);
                menu = WORK;
                if (previous_squad != menu->selected_squad) {
                    menu->stock.first_visible = 0;
                    menu->stock.position = 0;
                    menu->stock.last_index = army_org_build_squad_pack_item_list();
                    menu->pack.first_visible = 0;
                    menu->pack.position = 0;
                    menu->pack.last_index = WORK->squads[WORK->selected_squad].item_count - 1;
                }
            }
            break;
        }
        break;
    case 7:
        menu = WORK;
        entry = &g_item_inventory[ROW_INDEX(menu, menu->stock.position)];
        item = menu->squads[menu->selected_squad].items[menu->pack.position];
        switch (army_org_handle_list_input(&menu->pack.position)) {
        case 1:
            WORK->field_60B = 9;
            if (WORK->stock.position == WORK->stock.last_index) {
                if (item) {
                    army_org_play_sound_effect(0);
                    g_item_inventory[(u16)inventory_find_item_index(item)].field02--;
                    WORK->squads[WORK->selected_squad].items[menu->pack.position] = 0;
                } else {
                    army_org_play_sound_effect(7);
                }
            } else if (entry->field02 < entry->field03) {
                army_org_play_sound_effect(0);
                if (item) {
                    g_item_inventory[(u16)inventory_find_item_index(item)].field02--;
                }
                WORK->squads[WORK->selected_squad].items[menu->pack.position] = entry->field00;
                entry->field02++;
            } else {
                army_org_show_message(0x40058);
            }
            break;
        case 2:
            army_org_play_sound_effect(8);
            WORK->field_1E22 = 0;
            army_org_set_direction_cursor(282, 180, 1);
            WORK->field_09A--;
            WORK->menu_phase--;
            break;
        case 3:
            if (item) {
                army_org_play_sound_effect(16);
                army_org_show_message(item | 0x140000);
            }
            break;
        default:
            army_org_move_secondary_list_cursor(&WORK->stock);
            break;
        }
        break;
    case 8:
        army_org_close_window_by_id(0x400);
        army_org_close_window_by_id(0x800);
        WORK->menu_phase = 99;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 99:
        if (army_org_find_window(0x800)) {
            army_org_close_window_by_id(0x400);
            army_org_close_window_by_id(0x800);
            army_org_push_menu_state(10, 0, 0);
        } else {
            army_org_reset_menu_after_action();
        }
        break;
    }
}
