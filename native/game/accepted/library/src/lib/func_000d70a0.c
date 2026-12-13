#include "game/army_org_inventory_menu.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, offset) (*(u16 *)((base) + (offset)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define SQUAD(base) (((ArmyOrgWorkspace *)(base))->squads[H(base, 0x18C)])
#define CURSOR(base, offset) ((ArmyOrgListCursor *)((base) + (offset)))
#define STOCK(base) CURSOR(base, 0x1BDA)
#define PACK(base) CURSOR(base, 0x1BE4)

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
    u8 *menu;
    u16 buttons, action, previous_squad, item;
    u8 allowed;
    ScenarioInventory *entry;

    switch (PHASE(WORK)) {
    case 0:
        if (!army_org_build_squad_pack_item_list()) {
            PHASE(WORK) = 99;
            army_org_show_message(0x40013);
        } else {
            PHASE(WORK)++;
            army_org_show_message(0x50011);
        }
        break;
    case 1: {
        u8 *view;
        u8 *active;
        u8 *current;
        u8 *phase_menu;
        s16 position;

        view = WORK;
        view[0x14D] = 2;
        active = WORK;
        H(view, 0x136) = 12;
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
        current = WORK;
        current[0x9C] = 1;
        phase_menu = WORK;
        H(current, 0xA4) = 2;
        PHASE(phase_menu)++;
    }
        /* fall through */
    case 2:
        army_org_create_selection_panel();
        PHASE(WORK)++;
        /* fall through */
    case 3:
        WORK[0x9A] = 0;
        army_org_update_selection_list_flags(1, 9, 0);
        PHASE(WORK)++;
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            u8 *menu = WORK;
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
            PHASE(WORK) = 8;
        } else if (buttons & 0x8000) {
            switch (army_org_check_squad_selection(H(WORK, 0x18C), 9, 0)) {
            case -1:
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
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
        u8 *menu, *cursor, *display;

        func_000d79a0(H(WORK, 0x18C));
        menu = WORK;
        STOCK(menu)->first_visible = 0;
        STOCK(menu)->position = 0;
        STOCK(menu)->visible_count = 6;
        {
            u16 count = army_org_build_squad_pack_item_list();

            cursor = WORK;
            STOCK(menu)->last_index = count;
        }
        PACK(menu)->first_visible = 0;
        PACK(menu)->position = 0;
        PACK(menu)->visible_count = 5;
        PACK(menu)->last_index = SQUAD(cursor).item_count - 1;
        cursor[0x99] = 1;
        display = WORK;
        H(cursor, 0x19A) = 8;
        display[0x609] = 0;
        army_org_set_direction_cursor(282, 180, 1);
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        if (WORK[0x9E]) {
            WORK[0x9E] = 0;
            army_org_show_message_at(0x5002A, 1);
        } else {
            army_org_push_menu_state(10, 0, 0);
        }
        break;
    }
    case 6:
        menu = WORK;
        action = army_org_handle_list_input(&STOCK(menu)->position);
        switch (action) {
        case 1:
            switch (army_org_check_squad_selection(H(WORK, 0x18C), 9, 0)) {
            case -1:
                allowed = 0;
                if (STOCK(menu)->position == STOCK(menu)->last_index) {
                    allowed++;
                } else {
                    entry = &g_item_inventory[ROW_INDEX(WORK, STOCK(menu)->position)];
                    if (entry->field02 < entry->field03) {
                        allowed++;
                    } else {
                        army_org_show_message(0x40058);
                    }
                }
                if (allowed) {
                    army_org_play_sound_effect(6);
                    WORK[0x1E22] = 1;
                    army_org_set_direction_cursor(282, 128, 1);
                    WORK[0x9A]++;
                    PHASE(WORK)++;
                } else if (PHASE(WORK) == 6) {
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
            u8 *menu;
            army_org_play_sound_effect(8);
            army_org_close_window_by_id(0x400);
            army_org_close_window_by_id(0x800);
            WORK[0x99] = 0;
            menu = WORK;
            *(float *)(menu + 0x5F0) = *(float *)(menu + 0x5F4) = 0.0f;
            menu[0x9A] = 0;
            army_org_set_direction_cursor(30, 180, 0);
            PHASE(WORK) = 2;
            army_org_push_menu_state(10, 0, 0);
            break;
        }
        case 3:
            army_org_play_sound_effect(16);
            if (STOCK(menu)->position == STOCK(menu)->last_index) {
                army_org_show_message(0x140000);
            } else {
                army_org_show_message(g_item_inventory[ROW_INDEX(WORK, STOCK(menu)->position)].field00 | 0x140000);
            }
            break;
        default:
            if (army_org_read_menu_direction() < 0) {
                previous_squad = H(WORK, 0x18C);
                army_org_update_primary_selection(0, 1);
                menu = WORK;
                if (previous_squad != H(menu, 0x18C)) {
                    STOCK(menu)->first_visible = 0;
                    STOCK(menu)->position = 0;
                    STOCK(menu)->last_index = army_org_build_squad_pack_item_list();
                    PACK(menu)->first_visible = 0;
                    PACK(menu)->position = 0;
                    PACK(menu)->last_index = SQUAD(WORK).item_count - 1;
                }
            }
            break;
        }
        break;
    case 7:
        menu = WORK;
        entry = &g_item_inventory[ROW_INDEX(menu, STOCK(menu)->position)];
        item = SQUAD(menu).items[PACK(menu)->position];
        switch (army_org_handle_list_input(&PACK(menu)->position)) {
        case 1:
            WORK[0x60B] = 9;
            if (STOCK(WORK)->position == STOCK(WORK)->last_index) {
                if (item) {
                    army_org_play_sound_effect(0);
                    g_item_inventory[(u16)inventory_find_item_index(item)].field02--;
                    SQUAD(WORK).items[PACK(menu)->position] = 0;
                } else {
                    army_org_play_sound_effect(7);
                }
            } else if (entry->field02 < entry->field03) {
                army_org_play_sound_effect(0);
                if (item) {
                    g_item_inventory[(u16)inventory_find_item_index(item)].field02--;
                }
                SQUAD(WORK).items[PACK(menu)->position] = entry->field00;
                entry->field02++;
            } else {
                army_org_show_message(0x40058);
            }
            break;
        case 2:
            army_org_play_sound_effect(8);
            WORK[0x1E22] = 0;
            army_org_set_direction_cursor(282, 180, 1);
            WORK[0x9A]--;
            PHASE(WORK)--;
            break;
        case 3:
            if (item) {
                army_org_play_sound_effect(16);
                army_org_show_message(item | 0x140000);
            }
            break;
        default:
            army_org_move_secondary_list_cursor(STOCK(WORK));
            break;
        }
        break;
    case 8:
        army_org_close_window_by_id(0x400);
        army_org_close_window_by_id(0x800);
        PHASE(WORK) = 99;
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

