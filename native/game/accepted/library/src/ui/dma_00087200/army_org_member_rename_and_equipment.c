/*
 * Member selection for renaming and equipment changes in army organization.
 * ArmyOrgSelection supplies member, squad and legion at +0x18A through
 * +0x18E. EquipmentMenu overlays the same workspace. Its phase and step
 * are at +0x122 and +0x124, the inventory cursor at +0x1BDA, the one
 * based equipment slot at +0x1E20 and the class default ID at +0x24FC.
 *
 * For member eligibility, keep list marking and confirmation in sync in
 * army_org_check_member_selection (mode 2 for rename, 1 for equipment).
 * For gear changes, check the category filter, class lock mask and final
 * stock test together. A visible entry can have every copy reserved.
 */
#include "game/army_org.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_sprite_preview.h"
#include "game/army_org_window.h"
#include "game/army_org_window_calls.h"
#include "game/character_record.h"
#include "game/menu_cursor_stack.h"

typedef struct {
    u8 reserved_00[0x64];
    void *image;
    u8 reserved_68[0xA4 - 0x68];
    u16 flags;
    u8 reserved_A6[0x120 - 0xA6];
    u16 field_120;
    s16 phase, step;
    u8 reserved_126[0x130 - 0x126];
    u16 display_flags;
    u8 reserved_132[0x5F0 - 0x132];
    float field_5F0;
    u8 reserved_5F4[0x10AC - 0x5F4];
    s32 field_10AC;
    u8 reserved_10B0[0x10C4 - 0x10B0];
    u16 field_10C4;
    u8 reserved_10C6[0x1BDA - 0x10C6];
    ArmyOrgListCursor cursor;
    u8 reserved_1BE2[0x1E20 - 0x1BE2];
    u16 slot;
    u8 reserved_1E22[0x24F8 - 0x1E22];
    float scale;
    s32 default_slot;
} EquipmentMenu;

extern u8 D_801939D1;
extern u8 D_801939D4;
extern u8 D_801939D5;
extern u8 D_801939D6;
extern const u8 D_801EF870[];

void *resource_load_decompressed(u32 offset);
void *resource_free(void *ptr);
void army_org_update_default_selection(void);
void func_000b3438(void);
void army_org_show_message(s32 message);
void army_org_create_selection_panel(void);
void army_org_close_window_by_id(s32 id);
void func_000BA2C0(s32 type, s32 mode);
void army_org_clear_member_flags(s32 flags, s32 mode);
void func_000c4a40(void *buffer, s32 flag);
void army_org_load_class_sprite(s32 class_id, s32 gray);
u16 army_org_get_default_equipment_slot(s32 table, u8 member, u8 slot);
u16 army_org_build_matching_equipment_list(u16);
void army_org_unpack_slot_navigation_rows(s32 count, u8 *positions);
u8 *army_org_find_window(s32 id);
void army_org_update_primary_selection(u8 first, u8 second);
void army_org_show_equipment_member_panel(void);
void army_org_draw_equipment_choice_list(s32 first, s32 window, u8 alternate);
void army_org_draw_equipment_stat_comparison(s32 first, s32 window, u8 alternate);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
s32 army_org_handle_slot_navigation_input(u8 *positions, u16 *slot, u8 mode);
void army_org_restore_selection_panel(void);
void army_org_ensure_action_window(void);
u8 equipment_get_rank(s32 equipment);
u8 class_get_equipment_slot_lock_mask(s32 primary, s32 secondary);
void army_org_set_stored_equipment_slot(u8 *record, u16 slot, s32 item);

#define WORK g_army_org_workspace
#define EQUIPMENT(base) ((EquipmentMenu *)(base))
#define LIST(base) ((ArmyOrgSelection *)(base))
#define MEMBER(base) ((s16)LIST(base)->member)
#define SLOT(base) EQUIPMENT(base)->slot
#define ENTRY(cursor) g_equipment_inventory[ROW_INDEX(WORK, (cursor)->position)]

/* === Rename selection and handoff === */
/*
 * Choose the member for the name editor. On success, finish the image
 * transition, export the three selection IDs and request mode 14.
 * The name text itself is edited outside this handler.
 */
void army_org_update_member_rename_menu(void)
{
    u8 *state = g_army_org_workspace;
    s16 member = LIST(state)->member;
    u8 index = member;
    s16 phase = EQUIPMENT(state)->phase;
    CharacterRecord *record;
    void *image;
    u8 *display;

    switch (phase) {
    case 0:
        EQUIPMENT(state)->phase++;
        army_org_show_message(0x5001A);
        break;
    case 1:
        state[0x14D] = 1;
        display = g_army_org_workspace;
        LIST(state)->lists[0].active = 14;
        EQUIPMENT(display)->display_flags = 14;
        func_000BA2C0(0, 2);
        func_000b3438();
        EQUIPMENT(g_army_org_workspace)->phase++;
        /* fall through */
    case 2:
        /*
         * Mask 0x1E0 excludes the empty slot, ID zero and Soldiers. The checker
         * requires a primary class and mode 2 excludes primary classes from
         * 0x51 up. This mask omits the lock and availability checks for gear.
         */
        army_org_update_selection_list_flags(0, 0x1E0, 2);
        army_org_create_selection_panel();
        EQUIPMENT(g_army_org_workspace)->phase++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 3:
        EQUIPMENT(state)->field_10AC = 777;
        EQUIPMENT(state)->field_10C4 = 1;
        army_org_update_list_selection(0, 0, 2);
        EQUIPMENT(g_army_org_workspace)->phase++;
        break;
    case 4:
        record = &g_player_character_records[index].record;
        /* Detail input takes priority over back and confirm. An empty cell has no detail view. */
        if (D_800E8100 & 0x1000) {
            if (member != ARMY_ORG_EMPTY_SLOT) {
                D_801939D4 = member;
                func_000c4a40(state + 0x610, 0);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            /* Clear the list mark except on members that still carry bit 0x02. */
            army_org_clear_member_flags(0x80, 2);
            EQUIPMENT(g_army_org_workspace)->phase = 99;
        } else if (D_800E8100 & 0x8000) {
            switch (army_org_check_member_selection(index, 0x1E0, 2)) {
            case -1:
                g_army_org_workspace[0xA0] |= 0x80;
                army_org_play_sound_effect(6);
                EQUIPMENT(g_army_org_workspace)->phase++;
                break;
            case 6: case 7:
                army_org_show_message(0x40042);
                break;
            /* For a primary class at least 0x51, index this message group relative to 0x51. */
            case 9:
                army_org_play_sound_effect(7);
                army_org_load_class_sprite(record->primary_class_id, 0);
                army_org_show_message((record->primary_class_id - 0x51) | 0x1D0000);
                break;
            default:
                army_org_play_sound_effect(7);
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 5:
        state[0x609] = 0;
        army_org_close_window_by_id(0);
        {
            u8 *loaded, *display_state, *animation;
            u16 flags;
            image = resource_load_decompressed(0x01DCBFC2);
            loaded = g_army_org_workspace;
            loaded[0x10A9] = 0;
            display_state = g_army_org_workspace;
            EQUIPMENT(loaded)->image = image;
            flags = EQUIPMENT(display_state)->display_flags;
            display_state[0x5E5] = 0;
            animation = g_army_org_workspace;
            EQUIPMENT(display_state)->field_10C4 = 0;
            EQUIPMENT(display_state)->display_flags = flags | 0x400;
            EQUIPMENT(animation)->scale = 0.1f;
            EQUIPMENT(animation)->step = 0;
            EQUIPMENT(animation)->phase++;
        }
        break;
    case 6:
        switch (EQUIPMENT(state)->step) {
        case 0:
            /* Scale from 0.1 by a factor of 1.19 per update and release the image above 5. */
            EQUIPMENT(state)->scale *= 1.19f;
            if (EQUIPMENT(state)->scale > 5.0f) {
                resource_free(EQUIPMENT(state)->image);
                {
                    u8 *closing, *cleared;
                    closing = g_army_org_workspace;
                    closing[0x88] = 0;
                    cleared = g_army_org_workspace;
                    EQUIPMENT(closing)->display_flags = 0;
                    EQUIPMENT(cleared)->step++;
                }
            }
            break;
        case 1:
            /* For a legion member, resolve the selected squad through the current legion slot. */
            if (((ArmyOrgWorkspace *)state)->members[member].flags & 0x20) {
                LIST(state)->squad = ((ArmyOrgWorkspace *)state)->legions[LIST(state)->legion].squads[LIST(state)->legion_slot];
            }
            /* KMC schedules these halfword accesses differently through a struct. */
            /* Export member, squad and legion as bytes. The name editor receives mode 3. */
            D_801939D4 = *(u16 *)(WORK + 0x18A);
            D_801939D5 = *(u16 *)(WORK + 0x18C);
            D_801939D6 = *(u16 *)(WORK + 0x18E);
            D_801939D1 = 3;
            *(u16 *)(WORK + 0x120) = 14;
            break;
        }
        break;
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}

/* === Matching inventory and member checks === */
/*
 * Build the list for member and the active slot, showing four rows at
 * a time. Cache the class default separately from the effective ID, which
 * can come from a stored override. Invalid members and empty slots use
 * a single placeholder row with default zero.
 */
static void func_000d1564(u8 member) {
    u16 equipped_id;
    ArmyOrgListCursor *cursor;
    s32 index;
    if ((member == 0) | (member >= PLAYER_CHARACTER_TABLE_COUNT)) {
        equipped_id = 0;
        EQUIPMENT(WORK)->default_slot = 0;
        ARMY_ORG_WORKSPACE->field_1DED = 1;
    } else {
        equipped_id = army_org_get_character_equipment(0, member, (u8)SLOT(WORK));
        if (equipped_id == 0) {
            EQUIPMENT(WORK)->default_slot = 0;
            ARMY_ORG_WORKSPACE->field_1DED = 1;
        } else {
            EQUIPMENT(WORK)->default_slot = army_org_get_default_equipment_slot(0, member, (u8)SLOT(WORK));
            /* Match the category and require stock, including fully reserved entries. */
            ARMY_ORG_WORKSPACE->field_1DED = army_org_build_matching_equipment_list(equipped_id);
        }
    }
    cursor = &EQUIPMENT(WORK)->cursor;
    cursor->visible_count = 4;
    cursor->last_index = ARMY_ORG_WORKSPACE->field_1DED - 1;
    /* Search through the penultimate row. A miss naturally selects the final index. */
    for (index = 0; index < cursor->last_index; index++) {
        if (equipped_id == g_equipment_inventory[ROW_INDEX(WORK, index)].equipment_id) {
            break;
        }
    }
    cursor->position = index;
    /* Show the first page, the last full page or a page starting at the matched row. */
    if (index < cursor->visible_count) {
        cursor->first_visible = 0;
    } else if (cursor->last_index - cursor->visible_count < index) {
        cursor->first_visible = cursor->last_index - cursor->visible_count + 1;
    } else {
        cursor->first_visible = index;
    }
}

/*
 * Translate the equipment check for member into a message suffix.
 * Return zero to proceed, negative one for sound alone on an empty cell,
 * or a positive reason to combine with 0x40000. Mode 1 needs at least
 * one nonzero class default whose slot is unlocked.
 */
static inline s32 member_message(u8 member)
{
    switch (army_org_check_member_selection(member, 0x1E3, 1)) {
    case -1:
        return 0;
    case 1:
        return 0x32;
    case 2:
        return 0x33;
    case 6:
    case 7:
        return 0x34;
    case 8:
        return -1;
    default:
        return 0x27;
    }
}

/* === Equipment selection and replacement === */
/*
 * Select a member, then a slot, then an inventory entry. Phase 7 opens
 * the comparison and phase 8 commits an override or restores the default.
 * Only the override changes reservations. Total stock stays constant.
 */
void func_000d16d0(void)
{
    u16 buttons, old_slot, action, item, saved_slot, equipped_id;
    u8 member, primary, changed;
    s32 secondary;
    s32 message;
    CharacterRecord *character;
    ArmyOrgListCursor *cursor;
    InventoryEntry *entry;
    s32 current_item;
    u16 default_item;

    switch (MENU_PHASE) {
    case 0:
        MENU_PHASE++;
        army_org_show_message(0x50016);
        break;
    case 1: {
        u8 *menu, *active;
        /* Expand four navigation rows at +0x1E08. The slot numbers used for input start at one. */
        army_org_unpack_slot_navigation_rows(4, (u8 *)D_801EF870);
        menu = WORK;
        menu[0x14D] = 1;
        active = WORK;
        SLOT(menu) = 0;
        LIST(menu)->lists[0].active = 14;
        EQUIPMENT(active)->display_flags = 14;
        func_000BA2C0(0, 2);
        WORK[0x9C] = 1;
        MENU_PHASE++;
    }
        /* fall through */
    case 2:
        /* Compared with rename, bits 0x01 and 0x02 also check lock and availability. */
        army_org_update_selection_list_flags(0, 0x1E3, 1);
        army_org_create_selection_panel();
        MENU_PHASE++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 3: {
        u8 *menu = WORK;
        EQUIPMENT(menu)->field_10AC = 777;
        EQUIPMENT(menu)->field_10C4 = 1;
        army_org_update_list_selection(0, 0, 2);
        MENU_PHASE++;
    }
        /* fall through */
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            u8 *menu = WORK;
            if (MEMBER(menu) != ARMY_ORG_EMPTY_SLOT) {
                D_801939D4 = MEMBER(menu);
                func_000c4a40(menu + 0x610, menu[0x98] == 1);
                army_org_push_menu_state(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_clear_member_flags(0x80, 2);
            MENU_PHASE = 99;
        } else if (buttons & 0x8000) {
            message = member_message(MEMBER(WORK));
            if (message == -1) {
                army_org_play_sound_effect(7);
            } else if (!message) {
                army_org_play_sound_effect(6);
                if (army_org_find_window(17)) {
                    army_org_close_window_by_id(17);
                }
                SLOT(WORK) = 1;
                MENU_PHASE++;
            } else {
                army_org_show_message(message | 0x40000);
            }
        } else {
            army_org_update_primary_selection(0, 0);
        }
        break;
    case 5:
        func_000c6fe8(MEMBER(WORK));
        army_org_show_equipment_member_panel();
        army_org_open_animated_window(0x400, 10, army_org_draw_equipment_choice_list, 24, 216, 32, 224, 24, 146, 178, 224);
        MENU_PHASE++;
        /* fall through */
    case 6:
refresh_member:
        func_000d1564((u8)MEMBER(WORK));
        WORK[0x99] = 1;
        {
            u8 *selection = WORK, *display;
            selection[0x9A] = 0;
            display = WORK;
            EQUIPMENT(selection)->field_5F0 = 80.0f;
            display[0x10A9] = 9;
        }
        army_org_set_direction_cursor(282, 156, 1);
        MENU_PHASE++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 7:
        old_slot = SLOT(WORK);
        action = army_org_handle_slot_navigation_input(WORK + 0x1E08, &SLOT(WORK), 0);
        if (MEMBER(WORK) == ARMY_ORG_EMPTY_SLOT) {
            SLOT(WORK) = old_slot;
        }
        /* Refresh the item list before processing actions for a newly selected slot. */
        if (old_slot != SLOT(WORK)) {
            army_org_play_sound_effect(2);
            MENU_PHASE--;
            goto refresh_member;
        }
        member = (u8)MEMBER(WORK);
        switch (action) {
        case 3:
            if (member != ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(16);
                item = army_org_get_character_equipment(0, member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0, (u8)SLOT(WORK));
                army_org_show_message(item | 0x100000);
            } else {
                army_org_play_sound_effect(7);
            }
            break;
        case 2:
            army_org_restore_selection_panel();
            army_org_close_window_by_id(0x400);
            {
                u8 *selection = WORK, *display;
                selection[0x99] = 0;
                display = WORK;
                EQUIPMENT(selection)->field_5F0 = 0;
                display[0x10A9] = 0;
            }
            army_org_set_direction_cursor(0, 0, 0);
            army_org_ensure_action_window();
            MENU_PHASE = 3;
            army_org_push_menu_state(17, 0, 0);
            break;
        case 1:
            message = member_message(member);
            if (message == -1) {
                army_org_play_sound_effect(7);
            } else if (message != 0) {
                army_org_show_message(message | 0x40000);
            } else {
                character = &g_player_character_records[member].record;
                primary = character->primary_class_id;
                secondary = character->secondary_class_id;
                /* Require gear in the slot. Slots 1 through 4 test lock bits 1, 2, 4 and 8. */
                if (army_org_get_character_equipment(0, member, (u8)SLOT(WORK))
                    && !((class_get_equipment_slot_lock_mask(primary, secondary) >> (SLOT(WORK) - 1)) & 1)) {
                    army_org_play_sound_effect(6);
                    EQUIPMENT(WORK)->field_10C4 = 0;
                    WORK[0x9A] = 1;
                    army_org_set_direction_cursor(282, 132, 1);
                    /*
                     * Bit 0x10 requests a comparison. The defense preview temporarily
                     * sets 0x20 to substitute the highlighted ID in this occupied slot.
                     * The stat bonus sum skips zero IDs. The resistance bonus sum calls
                     * its adjustment for all four IDs, including zero.
                     */
                    WORK[0x1E22] = 1;
                    EQUIPMENT(WORK)->flags |= 0x10;
                    /*
                     * The panel compares raw stat plus current bonuses with the sum
                     * after substitution. It chooses direction before capping the
                     * displayed values at 999.
                     */
                    army_org_open_animated_window(3, 10, army_org_draw_equipment_stat_comparison, 288, 215, 296, 223, 188, 148, 296, 223);
                    MENU_PHASE++;
                    army_org_push_menu_state(10, 0, 0);
                } else {
                    army_org_show_message(0x4000C);
                }
            }
            break;
        default: {
            u8 last_member;

            last_member = (u8)MEMBER(WORK);
            army_org_update_primary_selection(0, 1);
            /* Changing members restarts slot navigation at the first slot. */
            if (last_member != MEMBER(WORK)) {
                MENU_PHASE = 6;
                SLOT(WORK) = 1;
                goto refresh_member;
            }
        }
            break;
        }
        break;
    case 8:
        cursor = &EQUIPMENT(WORK)->cursor;
        switch (army_org_handle_list_input(&cursor->position)) {
        case 3:
            army_org_play_sound_effect(16);
            {
                s32 help_item;

                member = (u8)MEMBER(WORK);
                if (member == ARMY_ORG_EMPTY_SLOT || !army_org_get_character_equipment(0, member, (u8)SLOT(WORK))) {
                    help_item = 0;
                } else {
                    help_item = ENTRY(cursor).equipment_id;
                }
                army_org_show_message(help_item | 0x100000);
            }
            break;
        case 2:
            /* Back drops the comparison and returns to slot navigation without touching inventory. */
            army_org_close_window_by_id(3);
            army_org_set_direction_cursor(282, 156, 1);
            WORK[0x1E22] = 0;
            {
                u8 *active = WORK, *phase;
                active[0x9A] = 0;
                phase = WORK;
                EQUIPMENT(active)->flags &= ~0x10;
                EQUIPMENT(phase)->field_10C4 = 1;
                EQUIPMENT(phase)->phase--;
            }
            army_org_push_menu_state(10, 0, 0);
            break;
        case 1:
            WORK[0x60B] = 9;
            member = (u8)MEMBER(WORK);
            if (member == ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(7);
                break;
            }
            character = &g_player_character_records[member].record;
            primary = character->primary_class_id;
            secondary = character->secondary_class_id;
            /* Read the effective and default IDs again because alternate input can move the slot. */
            equipped_id = army_org_get_character_equipment(0, member, (u8)SLOT(WORK));
            default_item = army_org_get_default_equipment_slot(0, member, (u8)SLOT(WORK));
            item = ENTRY(cursor).equipment_id;
            current_item = equipped_id;
            if (!current_item) {
                army_org_show_message(0x4000C);
                break;
            }
            /* Even the default must pass the rank check. The class lock is checked again below. */
            if (!equipment_get_rank(item)) {
                army_org_show_message(0x40062);
                break;
            }
            if ((class_get_equipment_slot_lock_mask(primary, secondary) >> (SLOT(WORK) - 1)) & 1) {
                army_org_show_message(0x4000C);
                break;
            }
            {
                s32 already_equipped;

                /* This block preserves the equipped ID register across the slot checks. */
                do { already_equipped = current_item == item; } while (0);
                if (already_equipped) {
                    army_org_play_sound_effect(7);
                    break;
                }
            }
            entry = &ENTRY(cursor);
            changed = 0;
            /*
             * inventory_recount_equipped counts the class default separately.
             * It needs no spare copy here. Every other choice needs free stock
             * in this inventory row.
             */
            if (default_item == entry->equipment_id || entry->equipped_count < entry->total_count) {
                u16 index;

                EQUIPMENT(WORK)->flags &= ~0x10;
                index = inventory_find_equipment_index(current_item);
                /* Release only the outgoing override. The default remains reserved. */
                if (default_item != current_item) {
                    g_equipment_inventory[index].equipped_count--;
                }
                /* Zero selects the class default. A stored nonzero replacement reserves one copy. */
                army_org_set_stored_equipment_slot((u8 *)character, SLOT(WORK), entry->equipment_id != default_item ? entry->equipment_id : 0);
                if (entry->equipment_id != default_item) {
                    entry->equipped_count++;
                }
                army_org_play_sound_effect(0);
                changed = 1;
            } else {
                army_org_play_sound_effect(7);
            }
            if (changed) {
                func_000c6fe8((u8)MEMBER(WORK));
                army_org_close_window_by_id(3);
                EQUIPMENT(WORK)->field_10AC = 777;
                EQUIPMENT(WORK)->field_10C4 = 1;
                WORK[0x10A9] = 9;
                army_org_set_direction_cursor(282, 156, 1);
                WORK[0x1E22] = 0;
                WORK[0x9A] = 0;
                MENU_PHASE--;
                army_org_push_menu_state(10, 0, 0);
            }
            break;
        default:
            /* Alternate directions switch equipment slots while the inventory list remains open. */
            saved_slot = SLOT(WORK);
            army_org_handle_slot_navigation_input(WORK + 0x1E08, &SLOT(WORK), 1);
            if (saved_slot != SLOT(WORK)) {
                func_000d1564((u8)MEMBER(WORK));
                army_org_play_sound_effect(2);
            }
            break;
        }
        break;
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}
