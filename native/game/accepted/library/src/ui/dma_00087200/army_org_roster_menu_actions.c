/*
 * Army organization messages, roster sorting, leader changes and reserve replenishment.
 *
 * ListMenuFields overlays the shared workspace. The action handler at +0x1BD4 uses the
 * phase at +0x122, with +0x9A for local edits and +0x9B for dialog results. Sorting uses a
 * signed key position at +0x1BDA, a SortMenu pointer at +0x1E24 and a separate pair of
 * words at +0x24FC for a manual pick.
 *
 * For changes to order, distinguish the six keys in each MenuList from the roster order
 * arrays and from the numbers assigned after a manual swap. For leader changes, check both
 * candidate marking and the separate column zero leadership test below.
 */

#include "game/army_org.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_menu_list.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_window_calls.h"
#include "game/army_records.h"
#include "game/character_record.h"
#include "game/menu_cursor_stack.h"

struct ListMenu;

typedef float f32;

typedef struct {
    u16 id[17];
} WinIdList;

typedef struct {
    f32 x;
    f32 y;
} PairF;

typedef struct {
    s16 position;
    u8 top, last;
} SavedCursor;

typedef struct {
    void *resources[4];
    SavedCursor cursors[8];
} SortMenu;

typedef struct {
    u8 values[10];
} SortHelpOffsets;

typedef struct {
    ArmyOrgListCursor cursor;
    s16 saved_row;
} SavedListCursor;

/* Partial views of the workspace used by the list and message handlers. */
typedef struct {
    u8 pad_00[0x9A];
    u8 edit_mode;
    u8 dialog_result;
    u8 pad_9C;
    u8 group;
    u8 pad_9E[0xA4 - 0x9E];
    s16 field_A4;
    u8 pad_A6[0x120 - 0xA6];
    s16 field_120;
    u16 phase;
    u8 pad_124[4];
    s32 field_128;
    u8 pad_12C[2];
    u16 timer;
    u16 menu_flags;
    u8 pad_132[0x182 - 0x132];
    u16 active_page, position, field_186;
    u8 pad_188[8];
    s16 field_190;
    u8 pad_192[10];
    s16 field_19C;
    u8 pad_19E[10];
    s16 field_1A8;
    u8 pad_1AA[0x5F0 - 0x1AA];
    PairF offset;
    u8 pad_5F8[0x10A4 - 0x5F8];
    s32 field_10A4;
    u8 pad_10A8[4];
    s32 field_10AC;
    u8 pad_10B0[0x14];
    u16 preview_open, field_10C6;
    s32 message, message_window, help_window;
    u8 pad_10D4[0x1BCC - 0x10D4];
    s16 field_1BCC;
    u8 pad_1BCE[6];
    s32 handler_index;
    u8 pad_1BD8[2];
    SavedListCursor list;
    u8 pad_1BE4[0x1E24 - 0x1BE4];
    SortMenu *sort;
    u8 pad_1E28[0x24FC - 0x1E28];
    s32 picked, picked_row;
} ListMenuFields;

#define LIST_MENU ((ListMenuFields *)g_army_org_workspace)

const s16 D_801EF188[] = { -2, 0, 12, 2, 14, 0 };
const float D_801EF194[][2] = { { 40.0f, 64.0f }, { -32.0f, 84.0f }, { 32.0f, 96.0f }, { 56.0f, 96.0f }, { 88.0f, 96.0f } };
const s16 D_801EF1BC[] = { 320, 0, 1, 2, 2, 3, 3, 3, 2, 2, 1, 99 };
static const u8 s_cursor_padding[12] = { 0 };

void army_org_update_squad_creation_menu(void);
void army_org_update_legion_creation_menu(void);
void army_org_update_soldier_replenishment_menu(void);
void army_org_update_roster_sort_menu(void);
void army_org_update_menu_exit_delay(void);
void army_org_update_squad_edit_menu(void);
void func_000d4400(void);
void func_000d558c(void);
void func_000d4e08(void);
void func_000d5c54(void);
void func_000d70a0(void);
void army_org_update_legion_assignment_menu(void);
void army_org_update_legion_removal_menu(void);
void army_org_update_legion_formation_menu(void);
void army_org_update_legion_slot_swap_menu(void);
void func_000d16d0(void);
void func_000cddf0(void);
void func_000D0380(void);
void func_000D0B84(void);
void army_org_update_member_rename_menu(void);
void army_org_update_item_use_menu(void);
void army_org_update_inventory_unequip_menu(void);
void func_000cd3e8(void);
void army_org_update_inventory_swap_menu(void);
void army_org_update_inventory_sort_menu(void);
void army_org_update_inventory_sale_menu(void);
void func_000cc828(void);
void func_000d60bc(void);

static void (*const D_801EF1E0[])(void) = {
    0,
    army_org_update_squad_creation_menu,
    0,
    army_org_update_legion_creation_menu,
    0,
    0,
    army_org_update_soldier_replenishment_menu,
    army_org_update_roster_sort_menu,
    army_org_update_menu_exit_delay,
    army_org_update_squad_edit_menu,
    func_000d4400,
    func_000d558c,
    func_000d4e08,
    func_000d5c54,
    func_000d70a0,
    army_org_update_legion_assignment_menu,
    army_org_update_legion_removal_menu,
    army_org_update_legion_formation_menu,
    army_org_update_legion_slot_swap_menu,
    func_000d16d0,
    func_000cddf0,
    func_000D0380,
    func_000D0B84,
    army_org_update_member_rename_menu,
    army_org_update_item_use_menu,
    army_org_update_inventory_unequip_menu,
    func_000cd3e8,
    army_org_update_inventory_swap_menu,
    army_org_update_inventory_sort_menu,
    army_org_update_inventory_sale_menu,
    0,
    func_000cc828,
    func_000d60bc,
    0,
    0,
    0,
};

extern u8 D_800E9C10;
extern u8 D_801939D8;
extern WinIdList D_801EFB20;
extern u8 D_801939D4;
extern u8 D_801939D5;
extern u8 D_801939D6;
extern const u8 table_000dc3f8[];
extern u8 g_character_roster_order[];
extern u8 D_80190F81;
extern s32 D_801939DC[];

void army_org_draw_portrait_message(s32 index, s32 window_address, u8 layer);
void army_org_prepare_window_text(s32 window, s32 value);
u8 *army_org_find_window(s32 id);
void *resource_free(void *p);
s32 army_org_find_window_index(s32 id);
void army_org_release_window(u8 *w);
void army_org_pop_menu_state(void);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_normalize_list_cursor(struct ListMenu *list);
void army_org_clear_member_flags(s32 clear, s32 set);
void army_org_clear_squad_flags(s32 clear, s32 set);
void army_org_clear_legion_flags(s32 clear, s32 set);
void *resource_alloc(u32 size);
void *resource_load_decompressed(u32 key);
void army_org_draw_tabbed_sort_menu(s32 first, s32 window, u8 alternate);
void army_org_update_default_selection(void);
void army_org_update_primary_selection(u8 first, u8 second);
void army_org_realign_roster_view_origin(void);
void army_org_create_selection_panel(void);
void army_org_close_window_by_id(s32 id);
void func_000BA2C0(s32 slot, s32 selection);
void army_org_renumber_from_list_order(u8 mode);
u16 army_org_build_free_member_list(void);
u16 army_org_build_roster_member_list(void);
u16 army_org_build_independent_squad_list(void);
u16 army_org_build_squad_list(void);
void army_org_build_legion_list(void);
void func_000c4a40(void *buffer, s32 mode);
u16 func_000c53a8(ArmyOrgSelectionCursor *menu);
void army_org_sort_roster_orders(u8 mode);
u16 army_org_count_squad_leader_candidates(u16 squad);
s32 army_org_is_protected_member(u8 member);
s32 army_org_find_squad_legion(s32 squad);
u8 class_get_leadership(s32 primary, s32 secondary);
void army_org_set_squad_leader_slot(u16 squad, u16 slot);
void army_org_refresh_selection_panel(void);
void army_org_move_formation_cursor(s32 squad);
void army_org_disband_legion(u16 legion);
void bzero(void *p, s32 n);
u16 army_org_build_soldier_replenishment_list(void);
s32 army_org_check_menu_input_mask_0x2020(void);
s32 army_org_check_menu_input_mask_0x10(void);

static void func_000b6a90(s32 dir);

/* === Messages and help === */

/*
 * Open window 0x100 for message value and push mode 11. The upper halfword selects the
 * drawing callback and height. With check enabled, kind 0x50000 can return before any
 * window or state change.
 */
void army_org_open_message_window(s32 value, s32 placement, s32 check)
{
    s32 kind = value & 0xFFFF0000;
    s32 height;
    ArmyOrgWindowCallback callback;
    s32 top;
    s32 bottom;
    s16 target_top;
    s16 target_bottom;
    s32 window;

    if (((kind == 0x1C0000) | (kind == 0x1D0000)) || kind == 0x1E0000) {
        callback = army_org_draw_portrait_message;
        height = 56;
    } else {
        callback = func_00090E54;
        height = 40;
    }
    /*
     * The suppression test uses the low byte of check and requires D_800E9C10 to be zero.
     */
    if ((u8)check && ((D_800E9C10 == 0) & (kind == 0x50000))) {
        return;
    }
    LIST_MENU->message = value;
    /*
     * Expand from a four pixel strip. Placement 1 ends at Y 207, 2 centers at 120 and all
     * other low byte values start at 24.
     */
    if ((u8)placement == 1) {
        top = 203;
        bottom = 207;
        target_top = 207 - height;
        target_bottom = 207;
    } else if ((u8)placement == 2) {
        top = 118;
        bottom = 122;
        target_top = 120 - height / 2;
        target_bottom = 120 + height / 2;
    } else {
        top = 24;
        bottom = 28;
        target_top = 24;
        target_bottom = 24 + height;
    }
    /* The starting X span is 156 to 164. All three placements expand to 24 through 296. */
    window = army_org_open_animated_window(0x100, 18, callback, 156, top, 164, bottom,
                           24, target_top, 296, target_bottom);
    LIST_MENU->message_window = window;
    army_org_prepare_window_text(window, LIST_MENU->message);
    army_org_push_menu_state(11, 0, 0);
}

/* Show a checked message at the caller's placement. */
void army_org_show_message_at(s32 message, u8 placement) {
    army_org_open_message_window(message, placement, 1);
}

/* Use bottom placement when +0x98 is clear or detail is 1, otherwise use the top. */
static inline void show_org_message(s32 key)
{
    u8 *state = g_army_org_workspace;
    s32 flag;

    if (!state[0x98] || state[0x99] == 1) {
        flag = 1;
    } else {
        flag = 0;
    }
    army_org_open_message_window(key, flag, 1);
}

/* Show message with the placement selected by the current view. */
void army_org_show_message(s32 message)
{
    show_org_message(message);
}

/*
 * Show message and seed its choice byte from value. The write assumes window 0x100 exists
 * even after the optional message check.
 */
void army_org_show_message_with_choice(s32 message, s32 value)
{
    show_org_message(message);
    ((ArmyOrgWindow *)army_org_find_window(0x100))->field_E7 = value;
}

/* Create help window 5 or pass its old data to func_000016C4 before setting message. */
void army_org_set_help_message(s32 message) {
    u8 *window = army_org_find_window(5);
    u8 *previous = window;
    if (window == 0) {
        LIST_MENU->help_window = army_org_open_animated_window(5, 10, func_00090E54, 0x9C, 0xD6, 0xA4, 0xDE, 0x18, 0xB6, 0x128, 0xDE);
    } else {
        resource_free(((ArmyOrgWindow *)previous)->data);
    }
    army_org_prepare_window_text((s16)army_org_find_window_index(5), message);
}

/* === Action cleanup === */

/*
 * Reset selection, preview and camera state, clean up action windows and return to menu
 * mode 10. This path leaves the unpacked army in the workspace.
 */
void army_org_reset_menu_after_action(void) {
    WinIdList ids;
    s32 i;
    u8 *window;
    u16 *id;
    D_801939D8 = 0;
    g_army_org_workspace[0x9E] = 1;
    LIST_MENU->field_A4 = 0;
    g_army_org_workspace[0xA2] = 0;
    army_org_set_direction_cursor(0, 0, 0);
    g_army_org_workspace[0x1E22] = 0;
    g_army_org_workspace[0x97] = 0;
    g_army_org_workspace[0x9C] = 0;
    g_army_org_workspace[0x99] = 0;
    LIST_MENU->field_190 = 0x1E;
    LIST_MENU->field_19C = 0xFD;
    LIST_MENU->field_1A8 = 0;
    LIST_MENU->offset.x = LIST_MENU->offset.y = 0.0f;
    /* Restore the primary active mask and disable the second list. */
    ((ArmyOrgSelection *)g_army_org_workspace)->lists[0].active = 0xE;
    ((ArmyOrgSelection *)g_army_org_workspace)->lists[1].active = 0;
    LIST_MENU->offset.x = LIST_MENU->offset.y = 0.0f;
    /* Match each of the ten physical window IDs against the list ending in 0xFFFF. */
    ids = D_801EFB20;
    for (i = 0; i < 10; i++) {
        window = (u8 *)&ARMY_ORG_WINDOWS->windows[i];
        id = ids.id;
        if (window != 0) {
            for (; *id != 0xFFFF; id++) {
                if (*id == ((ArmyOrgWindow *)window)->id) {
                    army_org_release_window(window);
                    break;
                }
            }
        }
    }
    /* Skip the extra lookups for inventory windows 0x400, 3 and 5 while +0xA1 is 1. */
    if (g_army_org_workspace[0xA1] != 1) {
        window = army_org_find_window(0x400);
        if (window != 0) {
            army_org_release_window(window);
        }
        window = army_org_find_window(3);
        if (window != 0) {
            army_org_release_window(window);
        }
        window = army_org_find_window(5);
        if (window != 0) {
            army_org_release_window(window);
        }
    }
    /* Restore draw order 0 through 4 before reconciling the primary cursor. */
    for (i = 0; i < 5; i++) {
        (g_army_org_workspace + i)[0x92] = i;
    }
    army_org_normalize_list_cursor((struct ListMenu *)(g_army_org_workspace + 0x134));
    /*
     * With keep masks of zero, clear bits 0x83 on members and 0x80 on squads and legions.
     * Member zero is then cleared in full.
     */
    army_org_clear_member_flags(0x83, 0);
    army_org_clear_squad_flags(0x80, 0);
    army_org_clear_legion_flags(0x80, 0);
    LIST_MENU->edit_mode = 0;
    ARMY_ORG_WORKSPACE->members[0].flags = 0;
    g_army_org_workspace[0x14D] = 0;
    g_army_org_workspace[0x609] = 0;
    LIST_MENU->menu_flags = 1;
    if (!(g_army_org_workspace[0xA0] & 2)) {
        LIST_MENU->field_1BCC = 1;
    }
    g_army_org_workspace[0x10A9] = 0;
    LIST_MENU->preview_open = 0;
    g_army_org_workspace[0x10B9] = 0;
    LIST_MENU->field_10C6 = 0;
    g_army_org_workspace[0x10A8] = g_army_org_workspace[0x10B8] = 0;
    LIST_MENU->offset.x = LIST_MENU->offset.y = 0.0f;
    g_army_org_workspace[0x60B] = 0;
    LIST_MENU->field_128 = 0;
    army_org_pop_menu_state();
    army_org_push_menu_state(0xA, 0, 0);
}

/* === Sort keys and manual roster order === */

/* The three group lookups and help offsets share the original data owner. */
typedef struct {
    u8 pad_000[0x178];
    u16 active[3];
    u8 pad_17E[2];
    u8 page[3];
    u8 pad_183;
    u8 mode[3];
    u8 pad_187[0x1AC - 0x187];
    SortHelpOffsets help;
} RosterSortTables;

#define SORT_TABLES ((const RosterSortTables *)table_000dc3f8)
#define WORK g_army_org_workspace
#define SAVED_ROW(cursor) (((SavedListCursor *)(cursor))->saved_row)
#define GROUP LIST_MENU->group
#define ORDER D_80193A51[GROUP]
#define PICKED LIST_MENU->picked
#define PICKED_ROW LIST_MENU->picked_row
#define POSITION LIST_MENU->position
#define VIEW ((ArmyOrgSelection *)WORK)

/* Keep these halfword reads separate so KMC preserves the byte store order. */
static inline u16 selected_id(const u16 *id)
{
    return *id;
}

/* Clear the manual pick bit on the saved object ID in the current group. */
static inline void clear_row_mark(void)
{
    switch (GROUP) {
    case 2:
        ARMY_ORG_WORKSPACE->members[PICKED].flags &= 0x7F;
        break;
    case 1:
        ARMY_ORG_WORKSPACE->squads[PICKED].flags &= 0x7F;
        break;
    case 0:
        ARMY_ORG_WORKSPACE->legions[PICKED].flags &= 0x7F;
        break;
    }
}

/* Reuse help window 5 after freeing its data, or open it for the first sort hint. */
static inline void show_sort_help(s32 message)
{
    u8 *window = army_org_find_window(5);
    if (!window) {
        LIST_MENU->help_window = army_org_open_animated_window(5, 10, func_00090E54, 156, 214, 164, 222, 24, 182, 296, 222);
    } else {
        resource_free(((ArmyOrgWindow *)window)->data);
    }
    army_org_prepare_window_text((s16)army_org_find_window_index(5), message);
}

/* Show at most three key rows. MenuList.last is the inclusive final key index. */
static inline void set_visible_rows(ArmyOrgListCursor *cursor)
{
    s32 count;

    cursor->last_index = ORDER.last;
    count = cursor->last_index + 1;
    if (count >= 4)
        count = 3;
    cursor->visible_count = count;
}

/* Reset the supplied list's current and remembered positions and all three shared IDs. */
static inline void reset_rows(ArmyOrgSelectionCursor *list)
{
    list->cursor = list->previous_cursor = 0;
    list->field_0E = 0;
    POSITION = 0;
    list->member_cursor = list->squad_cursor = list->legion_cursor = 0;
    VIEW->member = VIEW->squad = VIEW->legion = 0;
}

/*
 * Drive the sort window and manual ordering for legions (group 0), squads (1) and members
 * (2). Row -2 applies the keys and row -1 enters manual ordering. Nonnegative rows edit a
 * key's priority or direction. When the workspace is packed, each of the six roster keys
 * keeps its low four bits and stores its direction in bit 0x80.
 */
void army_org_update_roster_sort_menu(void)
{
    ListMenuFields *menu = LIST_MENU;
    ArmyOrgSelectionCursor *list = &VIEW->lists[0];
    ArmyOrgListCursor *cursor;
    s16 previous = -1;
    s8 changed;
    u8 old_group;
    s32 action, direction;
    SortMenu *sort;
    s32 i;
    SavedCursor *entry;

    switch ((s16)menu->phase) {
    case 0:
        sort = resource_alloc(sizeof(SortMenu));
        LIST_MENU->sort = sort;
        sort->resources[2] = resource_load_decompressed(0x1DC81D8);
        sort->resources[3] = resource_load_decompressed(0x1DC85F6);
        /* Start on the group corresponding to the current page, defaulting to members. */
        if (LIST_MENU->active_page == 4)
            GROUP = 0;
        else if (LIST_MENU->active_page == 3)
            GROUP = 1;
        else
            GROUP = 2;
        WORK[0x97] = 4 - GROUP;
        list->mode = *(SORT_TABLES->mode + GROUP);
        list->active = *(SORT_TABLES->active + GROUP);
        for (i = 0; i < 3; i++) {
            entry = &sort->cursors[i];
            entry->position = -2;
            entry->top = 0;
            entry->last = ORDER.last;
        }
        /*
         * Here +0x1E00 holds three availability bytes. The member group is always enabled.
         */
        WORK[0x1E00] = ARMY_ORG_WORKSPACE->legion_count != 0;
        WORK[0x1E01] = ARMY_ORG_WORKSPACE->squad_count != 0;
        WORK[0x1E02] = 1;
        WORK[0x1DFF] = 0;
        for (i = 0; i < 3; i++) {
            if ((WORK + i)[0x1E00])
                WORK[0x1DFF]++;
        }
        /*
         * Temporarily include assigned squads and members in both the indices and the
         * counts used for scrolling. Phase 99 restores the filtered lists.
         */
        army_org_build_legion_list();
        ARMY_ORG_WORKSPACE->independent_squads = army_org_build_squad_list();
        ARMY_ORG_WORKSPACE->free_members = army_org_build_roster_member_list();
        LIST_MENU->menu_flags = *(SORT_TABLES->active + GROUP);
        list->page = list->previous_page = list->field_04 = *(SORT_TABLES->page + GROUP);
        reset_rows(list);
        LIST_MENU->field_186 = 100;
        army_org_realign_roster_view_origin();
        WORK[0x609] = 3;
        MENU_PHASE++;
        /* fall through */
    case 1:
        cursor = &LIST_MENU->list.cursor;
        cursor->position = -2;
        cursor->first_visible = 0;
        set_visible_rows(cursor);
        army_org_open_animated_window(0x800, 10, army_org_draw_tabbed_sort_menu, 288, 168, 296, 176, 188, 22, 296, 176);
        LIST_MENU->edit_mode = 0;
        WORK[0x97] = 4 - GROUP;
        army_org_set_direction_cursor(30, 30, 1);
        MENU_PHASE++;
        changed = 2;
        goto update_help;
    case 2:
        cursor = &menu->list.cursor;
        previous = cursor->position;
        old_group = GROUP;
        changed = 0;
        /*
         * While editing a key, 0x200 forces its direction flag off and 0x100 forces it on.
         * Outside a key edit the same inputs step between enabled groups.
         */
        if (D_800E8700 & 0x200) {
            if (previous >= 0 && LIST_MENU->edit_mode) {
                if (ORDER.flags[previous]) {
                    army_org_play_sound_effect(6);
                    ORDER.flags[cursor->position] = 0;
                    changed = 1;
                }
            } else {
                direction = -1;
                goto move_group;
            }
        } else if (D_800E8700 & 0x100) {
            if (previous >= 0 && LIST_MENU->edit_mode) {
                if (!ORDER.flags[previous]) {
                    army_org_play_sound_effect(6);
                    ORDER.flags[cursor->position] = 1;
                    changed = 1;
                }
            } else {
                direction = 1;
            move_group:
                changed++;
                func_000b6a90(direction);
            }
        } else if (!(D_800E8700 & 0x800)) {
            goto handle_input;
        } else if (previous <= 0) {
            /*
             * Handle movement into the two negative command rows outside normal list input.
             */
            if (previous == 0) {
                if (LIST_MENU->edit_mode == 3) {
                    SAVED_ROW(cursor) = previous;
                    LIST_MENU->edit_mode = 5;
                } else if (LIST_MENU->edit_mode == 4) {
                    LIST_MENU->edit_mode = 0;
                }
            }
            if (cursor->position >= -1 && LIST_MENU->edit_mode < 3) {
                army_org_play_sound_effect(2);
                cursor->position--;
                changed = 1 - cursor->position;
            }
        } else {
        handle_input:
            action = army_org_handle_list_input(&cursor->position);
            switch (action) {
            case 1:
                WORK[0x60B] = 9;
                army_org_play_sound_effect(0);
                /*
                 * The sorter numbers modes in reverse group order. Rebuild only the
                 * affected index list after it rearranges the order bytes.
                 */
                if (cursor->position == -2) {
                    army_org_play_sound_effect(0);
                    /*
                     * Squad and legion keys 2 and 5 average level and alignment without
                     * soldiers. Key 3 totals row attacks and key 4 sums physical and magic
                     * defense previews across occupied cells.
                     */
                    army_org_sort_roster_orders(2 - GROUP);
                    switch (GROUP) {
                    case 0: army_org_build_legion_list(); break;
                    case 1: army_org_build_squad_list(); break;
                    case 2: army_org_build_roster_member_list(); break;
                    }
                } else if (cursor->position == -1) {
                    /*
                     * Close the sort and help windows before selecting rows directly on the
                     * roster.
                     */
                    army_org_close_window_by_id(0x800);
                    army_org_close_window_by_id(5);
                    army_org_set_direction_cursor(0, 0, 0);
                    MENU_PHASE++;
                    changed = -1;
                    army_org_push_menu_state(10, 0, 0);
                } else {
                    /*
                     * The first confirmation selects a key. Confirming again in state 3
                     * falls through to the same direction toggle as state 4.
                     */
                    switch (LIST_MENU->edit_mode) {
                    case 0:
                        army_org_play_sound_effect(6);
                        LIST_MENU->edit_mode = 3;
                        break;
                    case 3:
                        LIST_MENU->edit_mode = 0;
                        /* fall through */
                    case 4:
                        army_org_play_sound_effect(6);
                        ORDER.flags[cursor->position] ^= 1;
                        changed++;
                        break;
                    case 5: {
                        MenuList *order;
                        u8 swap;
                        s32 offset;
                        u8 *table = (u8 *)D_80193A51;
                        s32 row, other;

                        army_org_play_sound_effect(0);
                        /* Split the group stride from the base so KMC loads both rows first. */
                        offset = GROUP * sizeof(MenuList);
                        row = cursor->position;
                        other = SAVED_ROW(cursor);
                        order = (MenuList *)(offset + table);
                        /*
                         * Moving a key in state 5 exchanges its direction flag along with
                         * its priority.
                         */
                        swap = order->values[row];
                        order->values[row] = order->values[other];
                        order->values[SAVED_ROW(cursor)] = swap;
                        swap = order->flags[cursor->position];
                        order->flags[cursor->position] = order->flags[SAVED_ROW(cursor)];
                        order->flags[SAVED_ROW(cursor)] = swap;
                        changed = 1;
                        LIST_MENU->edit_mode = 0;
                        break;
                    }
                    }
                }
                break;
            case 2:
                army_org_play_sound_effect(1);
                /*
                 * Cancel exits only from the idle substate. Otherwise it cancels the key
                 * edit.
                 */
                if (!LIST_MENU->edit_mode)
                    MENU_PHASE = 99;
                LIST_MENU->edit_mode = 0;
                break;
            default:
                if (previous != cursor->position) {
                    /*
                     * Remember the original key when movement turns a selection into a
                     * swap.
                     */
                    if (LIST_MENU->edit_mode == 3) {
                        SAVED_ROW(cursor) = previous;
                        LIST_MENU->edit_mode = 5;
                    } else if (LIST_MENU->edit_mode == 4) {
                        LIST_MENU->edit_mode = 0;
                    }
                } else {
                    army_org_update_primary_selection(0, 1);
                }
                break;
            }
        }
        if (old_group != GROUP) {
            SavedCursor *old;
            SortMenu *groups;
            ListMenuFields *workspace;
            s16 blank;

            list->active = *(SORT_TABLES->active + GROUP);
            list->mode = *(SORT_TABLES->mode + GROUP);
            LIST_MENU->menu_flags = *(SORT_TABLES->active + GROUP);
            list->page = list->field_04 = *(SORT_TABLES->page + GROUP);
            reset_rows(list);
            WORK[0x97] = 4 - GROUP;
            LIST_MENU->field_186 = 100;
            army_org_realign_roster_view_origin();
            WORK[0x609] = 3;
            workspace = LIST_MENU;
            blank = -2;
            groups = workspace->sort;
            old = &groups->cursors[old_group];
            entry = &groups->cursors[workspace->group];
            /*
             * Remember the old top row but reset its selection to the apply command on
             * return.
             */
            old->position = blank;
            old->top = cursor->first_visible;
            cursor->position = entry->position;
            cursor->first_visible = entry->top;
            set_visible_rows(cursor);
            WORK[0x1DFE] = ORDER.values[0];
        }
    update_help:
        /*
         * A group input can set changed to 1 even with a negative position. The first
         * branch then takes precedence over the command hints below.
         */
        if (changed == 1 || (cursor->position != previous && cursor->position >= 0)) {
            SortHelpOffsets help = SORT_TABLES->help;
            s32 group = GROUP;
            MenuList *order = &D_80193A51[group];
            /* The group-change path can reach this lookup with a signed cursor. */
            const u8 *row = (const u8 *)((u32)order + cursor->position);
            u8 offset = help.values[row[0]];
            /*
             * Use the low seven bits as a base. Bit 0x80 adds two per group before the
             * direction flag is added and the result narrowed to s8.
             */
            s8 key = (-(offset >> 7) & (group * 2)) + (offset & 127) +
                     row[ARMY_ORG_OFFSETOF(MenuList, flags)];
            show_sort_help(0x190000 | key);
        } else if (cursor->position < 0) {
            show_sort_help(cursor->position == -1 ? 0x190052 : 0x190051);
        }
        break;
    case 3:
        /*
         * Wait for window 0x800 to disappear, then enter manual ordering on page 2, 3 or 4.
         */
        if (!army_org_find_window(0x800)) {
            switch (GROUP) {
            case 2:
                func_000BA2C0(0, 2);
                ARMY_ORG_WORKSPACE->members[0].flags = 0x80;
                WORK[0x14D] = 0;
                LIST_MENU->field_10AC = 0x309;
                LIST_MENU->field_10A4 = 0;
                LIST_MENU->preview_open = 1;
                break;
            case 1:
                func_000BA2C0(0, 3);
                WORK[0x14D] = 2;
                break;
            case 0:
                func_000BA2C0(0, 4);
                WORK[0x14D] = 0;
                break;
            }
            army_org_create_selection_panel();
            WORK[0x97] = 0;
            PICKED = -1;
            MENU_PHASE++;
        }
        break;
    case 4:
        /* Only enter mode 13 when the detail lookup returns a mode other than 0xFFFF. */
        if (D_800E8100 & 0x1000) {
            s32 mode = func_000c53a8(list);
            if (mode == 0xFFFF) {
                army_org_play_sound_effect(7);
                break;
            }
            D_801939D4 = selected_id(&VIEW->member);
            D_801939D5 = selected_id(&VIEW->squad);
            D_801939D6 = selected_id(&VIEW->legion);
            func_000c4a40(WORK + 0x610, mode);
            army_org_push_menu_state(13, 1, 0);
        } else if (D_800E8100 & 0x8000) {
            /*
             * Member order reserves row zero and rejects picking the same row twice.
             * Neither check applies to squads or legions.
             */
            if (!POSITION && GROUP == 2) {
                army_org_play_sound_effect(7);
                break;
            }
            if (PICKED >= 0 && POSITION == PICKED_ROW && GROUP == 2) {
                army_org_play_sound_effect(7);
                break;
            }
            /*
             * Keep both the object ID for clearing bit 0x80 and the row for exchanging
             * order bytes.
             */
            if (PICKED < 0) {
                army_org_play_sound_effect(6);
                PICKED_ROW = POSITION;
                switch (GROUP) {
                case 2:
                    PICKED = (s16)VIEW->member;
                    ARMY_ORG_WORKSPACE->members[(s16)VIEW->member].flags |= 0x80;
                    break;
                case 1:
                    PICKED = VIEW->squad;
                    ARMY_ORG_WORKSPACE->squads[VIEW->squad].flags |= 0x80;
                    break;
                case 0:
                    PICKED = VIEW->legion;
                    ARMY_ORG_WORKSPACE->legions[VIEW->legion].flags |= 0x80;
                    break;
                }
            } else {
                u8 first, second, swap;
                army_org_play_sound_effect(0);
                first = POSITION;
                second = PICKED_ROW;
                /*
                 * The second pick swaps the order bytes immediately. Resolve the ID at the
                 * current position again after rebuilding the index list.
                 */
                switch (GROUP) {
                case 2:
                    ARMY_ORG_WORKSPACE->members[PICKED].flags &= 0x7F;
                    swap = g_character_roster_order[first];
                    g_character_roster_order[first] = g_character_roster_order[second];
                    g_character_roster_order[second] = swap;
                    army_org_build_roster_member_list();
                    VIEW->member = VIEW->member_indices[first];
                    break;
                case 1:
                    ARMY_ORG_WORKSPACE->squads[PICKED].flags &= 0x7F;
                    swap = g_army_squad_order[first];
                    g_army_squad_order[first] = g_army_squad_order[second];
                    g_army_squad_order[second] = swap;
                    army_org_build_squad_list();
                    VIEW->squad = VIEW->squad_indices[POSITION];
                    break;
                case 0:
                    ARMY_ORG_WORKSPACE->legions[PICKED].flags &= 0x7F;
                    swap = g_army_legion_order[first];
                    g_army_legion_order[first] = g_army_legion_order[second];
                    g_army_legion_order[second] = swap;
                    army_org_build_legion_list();
                    VIEW->legion = VIEW->legion_indices[POSITION];
                    break;
                }
                PICKED = -1;
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            /*
             * Cancel with no pending pick asks about renumbering. With a pick it only drops
             * the mark.
             */
            if (PICKED < 0) {
                army_org_close_window_by_id(0);
                WORK[0x10A9] = 0;
                LIST_MENU->preview_open = 0;
                MENU_PHASE++;
                {
                    s32 placement;

                    if (WORK[0x98] == 0 || WORK[0x99] == 1)
                        placement = 1;
                    else
                        placement = 0;
                    army_org_open_message_window(0x60012, placement, 1);
                }
            } else {
                clear_row_mark();
                PICKED = -1;
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 5:
        /*
         * Choice zero assigns numbers starting at one in the new order, skipping member row
         * zero. Declining leaves the completed swaps in effect.
         */
        if (!menu->dialog_result)
            army_org_renumber_from_list_order(2 - menu->group);
        if (PICKED >= 0)
            clear_row_mark();
        MENU_PHASE = 1;
        break;
    case 99:
        menu->edit_mode = 0;
        if (army_org_find_window(0x800)) {
            army_org_close_window_by_id(0x800);
            army_org_close_window_by_id(5);
            army_org_push_menu_state(10, 0, 0);
        } else {
            /*
             * Restore the independent and free counts before releasing the two resources
             * and SortMenu.
             */
            army_org_build_legion_list();
            ARMY_ORG_WORKSPACE->independent_squads = army_org_build_independent_squad_list();
            ARMY_ORG_WORKSPACE->free_members = army_org_build_free_member_list();
            sort = LIST_MENU->sort;
            resource_free(sort->resources[3]);
            resource_free(sort->resources[2]);
            resource_free(LIST_MENU->sort);
            list->page = list->field_04 = *(SORT_TABLES->page + GROUP);
            reset_rows(list);
            army_org_reset_menu_after_action();
        }
        break;
    }
}

/* === Exit and squad actions === */

/*
 * Start a ten tick delay and wait for the shared timer to reach zero. Phase 2 or 99 selects
 * exit mode 999.
 */
void army_org_update_menu_exit_delay(void) {
    ListMenuFields *menu = LIST_MENU;
    s16 phase = (s16)menu->phase;
    switch (phase) {
        case 0:
            menu->timer = 10;
            menu->phase++;
            break;
        case 1:
            if (menu->timer == 0) {
                menu->phase = phase + 1;
            }
            break;
        case 2:
        case 99:
            menu->field_120 = 999;
            break;
    }
}

#define LIST_SELECTION ((ArmyOrgListWorkspace *)g_army_org_workspace)

/*
 * Choose a squad, then a cell to become its leader. An ordinary accepted change writes the
 * cell and recalculates movement. Replacing a legion commander with a candidate whose
 * leadership is not 2 first requires a decision about disbanding the legion.
 */
void army_org_update_squad_leader_menu(void)
{
    ArmyOrgSquad *squad;
    u8 member;
    u8 leader;
    s32 squad_index;
    u8 *workspace = g_army_org_workspace;

    switch (*(s16 *)(workspace + 0x122)) {
    case 0:
        ((ArmyOrgListWorkspace *)workspace)->selection.lists[0].mode = 2;
        ((ArmyOrgListWorkspace *)workspace)->selection.lists[0].active = 12;
        LIST_MENU->menu_flags = 12;
        func_000BA2C0(0, 3);
        g_army_org_workspace[0x609] = 0;
        MENU_PHASE++;
        show_org_message(0x5000D);
        break;
    case 1:
        army_org_create_selection_panel();
        MENU_PHASE++;
        /* fall through */
    case 2:
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            MENU_PHASE = 99;
        } else if (D_800E8100 & 0x8000) {
            /*
             * Values from 0x80 upward can identify empty legion columns and cannot select a
             * squad here.
             */
            if (LIST_SELECTION->selection.squad < 0x80) {
                army_org_play_sound_effect(6);
                {
                    ListMenuFields *selection = LIST_MENU;
                    u8 *cursor;
                    ArmyOrgListWorkspace *list;

                    selection->edit_mode = 1;
                    cursor = g_army_org_workspace;
                    selection->active_page = 6;
                    cursor[0x10B9] = 5;
                    list = (ArmyOrgListWorkspace *)g_army_org_workspace;
                    *(s32 *)(cursor + 0x10BC) = 0x309;
                    *(s32 *)(cursor + 0x10B4) = 0;
                    *(u16 *)(cursor + 0x10C6) = 1;
                    /*
                     * Start on cell zero. The count is ignored, but the scan marks soldiers
                     * and members with a zero D_8016DEC4 result using bit 0x80 and clears
                     * it for other candidates.
                     */
                    list->selection.formation_slot = 0;
                    army_org_count_squad_leader_candidates(list->selection.squad);
                }
                LIST_SELECTION->selection.lists[0].mode = 1;
                MENU_PHASE++;
                if (g_army_org_workspace[0x9E]) {
                    g_army_org_workspace[0x9E] = 0;
                    show_org_message(0x50000);
                }
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 3:
        if (D_800E8100 & 0x8000) {
            squad_index = LIST_SELECTION->selection.squad;
            squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
            /*
             * leader is a member ID read through the stored cell index. member comes from
             * the newly selected cell.
             */
            leader = squad->members[ARMY_ORG_WORKSPACE->squads[squad_index].leader];
            member = squad->members[LIST_SELECTION->selection.formation_slot];
            if (member != ARMY_ORG_EMPTY_SLOT) {
                /*
                 * Protection applies to the outgoing leader. The helper checks IDs 1
                 * through 99 for class bytes 0x51, 0x52, 0x53 or 0xA3.
                 */
                if ((u8)army_org_is_protected_member(leader)) {
                    show_org_message(0x4001D);
                    break;
                }
            } else {
                army_org_play_sound_effect(7);
                break;
            }
            /*
             * An occupied but marked candidate gets a different message from a protected
             * leader.
             */
            if (ARMY_ORG_WORKSPACE->members[member].flags & 0x80) {
                show_org_message(0x4000F);
            } else {
                /*
                 * Only the assigned squad in column zero needs the extra leadership
                 * comparison.
                 */
                if ((squad->flags & ARMY_ORG_FLAG_ASSIGNED) &&
                    ARMY_ORG_WORKSPACE->legions[(u8)army_org_find_squad_legion((u8)LIST_SELECTION->selection.squad)].squads[0] ==
                        LIST_SELECTION->selection.squad) {

                    if (class_get_leadership(g_player_character_records[member].record.primary_class_id,
                                             g_player_character_records[member].record.secondary_class_id) != 2) {
                        MENU_PHASE++;
                        show_org_message(0x6002A);
                        break;
                    }
                }
                army_org_play_sound_effect(0);
                army_org_set_squad_leader_slot(LIST_SELECTION->selection.squad, LIST_SELECTION->selection.formation_slot);
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            /* Keep marks on members with bit 0x02 while returning to squad selection. */
            army_org_clear_member_flags(0x80, 2);
            {
                ListMenuFields *selection = LIST_MENU;
                ArmyOrgListWorkspace *list;

                selection->edit_mode = 0;
                list = (ArmyOrgListWorkspace *)g_army_org_workspace;
                selection->active_page = 3;
                list->selection.lists[0].mode = 2;
            }
            army_org_refresh_selection_panel();
            LIST_MENU->field_10C6 = 0;
            MENU_PHASE--;
        } else {
            army_org_move_formation_cursor(LIST_SELECTION->selection.squad);
        }
        break;
    case 4:
        /*
         * Choice zero installs the leader before disbanding the selected legion. Other
         * answers return to the cell without writing a new leader.
         */
        if (LIST_MENU->dialog_result == 0) {
            army_org_set_squad_leader_slot(LIST_SELECTION->selection.squad, LIST_SELECTION->selection.formation_slot);
            army_org_disband_legion(LIST_SELECTION->selection.legion);
            army_org_build_independent_squad_list();
            army_org_clear_member_flags(0x80, 2);
            {
                ListMenuFields *selection = LIST_MENU;
                ArmyOrgListWorkspace *list;

                selection->edit_mode = 0;
                list = (ArmyOrgListWorkspace *)g_army_org_workspace;
                selection->active_page = 3;
                list->selection.lists[0].mode = 2;
            }
            army_org_refresh_selection_panel();
            LIST_MENU->field_10C6 = 0;
            /*
             * Released squads can change the available rows. Reconcile the primary cursor
             * again.
             */
            army_org_normalize_list_cursor((struct ListMenu *)&LIST_SELECTION->selection.lists[0]);
            g_army_org_workspace[0x609] = 3;
            MENU_PHASE -= 2;
        } else {
            MENU_PHASE--;
        }
        break;
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}

/*
 * Build the soldier refill list, spend the available reserve in list order and report the
 * number actually assigned in D_801939DC[0]. The builder visits unlocked squads in index
 * order and cells in formation order.
 */
void army_org_update_soldier_replenishment_menu(void) {
    switch (MENU_PHASE) {
        case 0:
            bzero(ARMY_ORG_WORKSPACE->list_entries, sizeof(ARMY_ORG_WORKSPACE->list_entries));
            /*
             * +0x1DEC counts eligible groups. +0x1DED receives the sum of three minus each
             * group count as a byte. Zero counts, full groups and status bit 0x04 are
             * excluded.
             */
            ARMY_ORG_WORKSPACE->field_1DED = army_org_build_soldier_replenishment_list();
            /* An empty reserve takes precedence over an empty shortage list. */
            if (D_80190F81 == 0) {
                MENU_PHASE = 99;
                show_org_message(0x40009);
            } else if (ARMY_ORG_WORKSPACE->field_1DED == 0) {
                MENU_PHASE = 99;
                show_org_message(0x4000E);
            } else {
                MENU_PHASE++;
            }
            break;
        case 1:
            /*
             * Compare demand with reserve before spending it. A partial refill adds
             * (maximum HP / 3) times the remaining reserve. A complete refill sets HP to
             * the full maximum.
             */
            if (ARMY_ORG_WORKSPACE->field_1DED > D_80190F81) {
                D_801939DC[0] = army_org_replenish_soldiers_from_reserve(g_army_org_workspace);
                MENU_PHASE++;
                show_org_message(0x4001A);
            } else {
                D_801939DC[0] = army_org_replenish_soldiers_from_reserve(g_army_org_workspace);
                MENU_PHASE++;
                show_org_message(0x40031);
            }
            break;
        case 2:
            /* Wait until the result window is gone before resetting the menu. */
            if (army_org_find_window(0x100) == 0) {
                MENU_PHASE = 99;
            }
            break;
        case 99:
            army_org_reset_menu_after_action();
            break;
    }
}

/* === Action dispatch and group navigation === */

/*
 * Run the indexed action unless one of the two state checks takes precedence. The first can
 * push mode 8 or 9. The second only runs outside phase zero and requests phase 99 of mode
 * 6.
 */
void army_org_dispatch_menu_action(void) {
    if ((u8)army_org_check_menu_input_mask_0x2020()) {
        g_army_org_workspace[0xA0] |= 0x82;
        army_org_push_menu_state(MENU_PHASE ? 9 : 8, 0, 0);
    } else if (MENU_PHASE != 0 && (u8)army_org_check_menu_input_mask_0x10()) {
        g_army_org_workspace[0xA0] |= 0x81;
        LIST_MENU->field_120 = 7;
        army_org_push_menu_state(6, 0x63, 0);
    } else {
        D_801EF1E0[LIST_MENU->handler_index]();
    }
}

/*
 * Cycle group +0x9D backward for dir -1 or forward for 1. Skip disabled groups and leave
 * the selection alone when fewer than two are available.
 */
static void func_000b6a90(s32 dir) {
    if (g_army_org_workspace[0x1DFF] >= 2) {
        if (dir == -1) {
            army_org_play_sound_effect(2);
            do {
                GROUP = (GROUP == 0) ? 2 : GROUP - 1;
            } while (CATEGORY(g_army_org_workspace) == 0);
        } else if (dir == 1) {
            army_org_play_sound_effect(2);
            do {
                GROUP = (GROUP + 1) % 3;
            } while (CATEGORY(g_army_org_workspace) == 0);
        }
    }
}
