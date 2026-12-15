/*
 * Army organization inventory setup, squad edits and legion membership.
 *
 * ArmyOrgWorkspace holds legion rows at +0x10D4, squad rows at +0x117C and member flags and
 * kinds at +0x1872. A squad stores its leader as a cell index. Cells hold member IDs or
 * 0xFF. Items use zero for an empty slot. A legion holds up to five squad indices with its
 * commander in column zero.
 *
 * army_org_unpack_workspace uses up to five saved member and position pairs to fill nine
 * cells. army_org_commit_squad updates these working rows. The separate packer
 * func_000c1d68 writes the leader in pair zero and packs nonzero item IDs into ten bytes.
 * Check both representations when changing formation or item limits.
 *
 * The squad creation menu stops at 29 squads and the legion creation menu stops at six
 * legions. Storage scans here cover 30 squad rows and ten legion rows. Squad 30 and legion
 * 10 serve as drafts. The exchange menu also uses squad rows 30 and 31.
 */

#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_window_calls.h"
#include "game/character_equipment_preview.h"

typedef union {
    u16 entries[157];
    struct { u16 maximum; s16 values[156]; } pool;
} ScenarioPoolView;
extern ScenarioPoolView D_80190F82;

typedef struct {
    u8 unk_00[0x17C];
    s16 x, y;
    s8 enabled;
    u8 unk_181;
    u16 mode;
    u8 unk_184[0x18D - 0x184];
    u8 selected_squad;
    u8 unk_18E[0x10D0 - 0x18E];
    s32 description_window;
    u8 unk_10D4[0x1BDA - 0x10D4];
    ArmyOrgListCursor cursor;
} SquadMenu;

#define SQUAD_MENU ((SquadMenu *)g_army_org_workspace)

extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
extern u8 D_80190F81;
extern u16 g_func_001957D0_normal_slots[];
extern u8 D_801936E0;

void army_org_close_window_by_id(s32 a);
void *resource_free(void *ptr);
u8 *army_org_find_window(s32 id);
s32 army_org_find_window_index(s32 id);
void army_org_prepare_window_text(s32 a, s32 b);
void army_org_draw_inventory_entry_details(s32 unused, s32 window_address, u8 page);
void army_org_draw_inventory_list(s32 unused, s32 window_address, u8 page);
u16 army_org_build_filtered_inventory_list(u16 k);
u16 army_org_build_independent_squad_list(void);
s32 army_org_find_squad_legion(s32 squad);
s32 inventory_find_item_index(s32 item);
void army_org_compact_squad_order(void);
void army_org_compact_legion_order(void);
void army_org_build_legion_list(void);
s32 func_000bd26c(s32 legion);
extern s32 army_org_get_squad_movement_type(s32);
void army_org_update_squad_item_capacity(s32 squad);
u16 army_org_build_free_member_list(void);
void army_org_rebuild_formation_draw_masks(s32 squad);
s32 army_org_calc_legion_field_0b(s32 legion);
void army_org_transition_window_callback(u8 *slot, ArmyOrgWindowCallback pending,
                                      s32 left, s32 top, volatile s32 right, volatile s32 bottom);
void army_org_draw_member_detail_panel(s32, s32, u8);
void army_org_draw_selection_summary(s32 unused, s32 window_address, u8 page);
void army_org_get_selection_panel_bounds(s16 *a, s16 *b, s16 *c, s16 *d);
void army_org_draw_formation_member_panel(s32, s32, u8);
void army_org_draw_formation_target_panel(s32 unused, s32 window_address, u8 page);
void army_org_get_member_preview_bounds(s16 *a, s16 *b, s16 *c, s16 *d);
void army_org_fade_in_alternate_window_callback(u8 *slot,
                                      ArmyOrgWindowCallback alternate, ArmyOrgWindowCallback pending,
                                      s32 left, volatile s32 top, volatile s32 right, volatile s32 bottom);
void army_org_draw_selection_with_member_stats(s32, s32, u8);
void army_org_draw_member_stats_and_portraits(s32, s32, u8);
void army_org_fade_out_pending_window_callback(u8 *slot,
                                      ArmyOrgWindowCallback callback, ArmyOrgWindowCallback pending,
                                      s32 left, volatile s32 top, volatile s32 right, volatile s32 bottom);
void army_org_set_window_start_bounds(u8 *w, s32 a, s32 b, s32 c, s32 d);
void army_org_crossfade_current_window_callback(u8 *w, s32 a, s32 b, s32 c, s32 d);
int event_flag_test(signed short);
void army_org_draw_army_totals(s32 unused, s32 window_address, u8 page);
void army_org_draw_sale_goth_balance(s32 unused, s32 window_address, u8 page);
void army_org_draw_right_aligned_name_banner(s32 unused, s32 window_address, u8 page);
u8 army_org_get_legion_menu_flag(void);
void army_org_draw_selected_entry_banner(s32 unused, s32 window_address, u8 page);

void army_org_disband_legion(u16 legion);
static void func_000b77f0(u16 id);
static u8 func_000b8600(void);
static u8 func_000b8634(void);
static u8 func_000b86c4(void);
u16 army_org_count_soldiers_from_hp(u8 member);

/* === Inventory categories and windows === */

/* Request closure of the list, adjacent panel and help window, then clear +0xA1. */
void army_org_close_inventory_windows(void)
{
    army_org_close_window_by_id(0x400);
    army_org_close_window_by_id(3);
    army_org_close_window_by_id(5);
    g_army_org_workspace[0xA1] = 0;
}

/* Open help window 5 or free its old data before setting message. */
static inline void open_desc_window(s32 message)
{
    u8 *window = army_org_find_window(5);
    ArmyOrgWindow *description = (ArmyOrgWindow *)window;

    if (window == 0) {
        SQUAD_MENU->description_window = army_org_open_animated_window(5, 10, func_00090E54, 0x9C, 0xD6, 0xA4, 0xDE, 0x18, 0xB6, 0x128, 0xDE);
    } else {
        resource_free(description->data);
    }
    army_org_prepare_window_text((s16)army_org_find_window_index(5), message);
}

/*
 * Open the inventory panels for the row at the current cursor position. Each halfword at
 * +0x1BEE is an inventory index. The entry at that index supplies the ID for the initial
 * help message.
 */
void army_org_open_inventory_windows(void)
{
    u16 index = *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[SQUAD_MENU->cursor.position];
    s32 message;
    ArmyOrgWindow *window;

    g_army_org_workspace[0xA1] = 1;
    /*
     * Tab IDs 7 and 8 select items. Initial item help uses 0x1B0000 here while
     * show_inventory_entry uses 0x140000 on subsequent updates.
     */
    if ((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] >= 7) {
        message = g_item_inventory[index].field00 | 0x1B0000;
    } else {
        message = g_equipment_inventory[index].equipment_id | 0x130000;
    }
    window = &ARMY_ORG_WINDOWS->windows[(s16)army_org_open_animated_window(
        0x400, 10, army_org_draw_inventory_list, 0x18, 0x16, 0x20, 0x1E, 0x18, 0x16, 0xB2, 0xB0)];
    /* The sale menu clears bit 0x04 when switching from the list to quantity input. */
    window->flags |= 4;
    army_org_open_animated_window(3, 10, army_org_draw_inventory_entry_details, 0x120, 0x18, 0x128, 0x20, 0xBC, 0x18, 0x128, 0xAE);
    open_desc_window(message);
}

/*
 * Build a compact list of nonempty tabs, populate the first tab and open its windows. The
 * filter checks nonzero ID and total stock, so fully assigned stacks can appear.
 * army_org_update_inventory_sale_menu limits sales to total minus assigned, uses price >> 2
 * per copy and caps the resulting balance at 9999999.
 */
void army_org_init_inventory_categories(void)
{
    s32 i;
    g_army_org_workspace[0x9D] = 0;
    g_army_org_workspace[0x1DFF] = 0;
    /*
     * Reset the tab IDs, saved positions and saved top rows. +0x9D indexes this compact
     * array, while +0x1DFF counts the tabs that passed the filter.
     */
    for (i = 0; i < 8; i++) {
        (g_army_org_workspace + i)[0x1E00] = 0;
        (g_army_org_workspace + i)[0x1DF6] = 0;
        (g_army_org_workspace + i)[0x1DEE] = 0;
        /*
         * Filters 0 through 5 test equipment. Filter 6 excludes item categories 3 and 4,
         * and filter 7 selects just those two categories.
         */
        if (army_org_build_filtered_inventory_list(i)) {
            u8 *st = g_army_org_workspace;
            u8 n = st[0x1DFF];
            st[0x1DFF] = n + 1;
            /* Store filter plus one so zero can denote an unused tab. */
            st[n + 0x1E00] = i + 1;
        }
    }
    g_army_org_workspace[0x1DFE] = 3;
    g_army_org_workspace[0x9B] = 0;
    g_army_org_workspace[0x9A] = 0;
    /*
     * Each filter overwrites the same list. Rebuild tab zero after the scan. The
     * subtraction assumes at least one nonempty tab.
     */
    ARMY_ORG_WORKSPACE->field_1DED = army_org_build_filtered_inventory_list((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1);
    SQUAD_MENU->cursor.position = 0;
    SQUAD_MENU->cursor.first_visible = 0;
    /*
     * Eight rows are visible. The last index is inclusive and uses the byte count at
     * +0x1DED.
     */
    SQUAD_MENU->cursor.visible_count = 8;
    SQUAD_MENU->cursor.last_index = ARMY_ORG_WORKSPACE->field_1DED - 1;
    army_org_open_inventory_windows();
}

/* === Legion capacity and disbanding === */

/*
 * Treat data as a legion row with an occupied commander column. Count the commander itself
 * plus one squad per soldier group in its formation. Drop occupied columns from 4 down to 1
 * until the stored count fits, then rebuild the independent list.
 */
void army_org_trim_legion_to_commander_capacity(u8 *data)
{
    ArmyOrgLegion *legion = (ArmyOrgLegion *)data;
    ArmyOrgSquad *squad;
    u8 *flags;
    s32 slot;
    s32 column;
    s32 capacity;
    u8 index;
    capacity = 1;
    squad = &ARMY_ORG_WORKSPACE->squads[legion->squads[0]];
    for (slot = 0; slot < 9; slot++) {
        index = squad->members[slot];
        /*
         * Each occupied ID from 100 up contributes one regardless of HP or group size. The
         * sum has no explicit clamp to five.
         */
        capacity += (index != 0xFF) & (index >= 100);
        if (index != 0xFF) {
            flags = &ARMY_ORG_WORKSPACE->members[index].flags;
            /*
             * Clear bit 0x20 on the commander's members. The removal loop below only
             * changes squad and legion rows.
             */
            *flags &= 0xDF;
        }
    }
    legion->capacity = capacity;
    for (column = 4; capacity < legion->count && column != 0; column--) {
        index = legion->squads[column];
        if (index != 0xFF) {
            squad = &ARMY_ORG_WORKSPACE->squads[index];
            /*
             * Only an assigned squad increases the independent count here. The entire squad
             * flags byte is then reset.
             */
            if (squad->flags & 8) {
                ARMY_ORG_WORKSPACE->independent_squads++;
            }
            squad->flags = 0;
            squad->legion = 0xFF;
            legion->squads[column] = 0xFF;
            legion->count--;
        }
    }
    army_org_build_independent_squad_list();
}

/*
 * Disband squad_index and release its members and item assignments. A commander first
 * disbands its legion. Detaching a subordinate column is handled separately by
 * army_org_detach_legion_squad.
 */
void army_org_disband_squad(u16 squad_index)
{
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    s32 slot;

    if (squad->flags & ARMY_ORG_FLAG_ASSIGNED) {
        u8 legion = army_org_find_squad_legion((u8)squad_index);
        if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == squad_index) {
            army_org_disband_legion(legion);
        }
    }
    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        if (squad->members[slot] != ARMY_ORG_EMPTY_SLOT) {
            func_000b77f0(squad->members[slot]);
            squad->members[slot] = ARMY_ORG_EMPTY_SLOT;
        }
    }
    /*
     * Visit all ten physical slots. Each nonzero ID returns one assignment by decrementing
     * field02, leaving total stock in field03 unchanged.
     */
    for (slot = 0; slot < ARMY_ORG_SQUAD_ITEM_SLOTS; slot++) {
        if (squad->items[slot]) {
            u16 inventory_index = inventory_find_item_index(squad->items[slot]);
            g_item_inventory[inventory_index].field02--;
            squad->items[slot] = 0;
        }
    }
    squad->leader = ARMY_ORG_EMPTY_SLOT;
    squad->number = 0;
    squad->flags = 0;
    /*
     * Skip both count decrements for draft 30. Commit adds to the counts for its
     * destination row.
     */
    if (squad_index != ARMY_ORG_PLAYER_SQUAD_LIMIT) {
        ARMY_ORG_WORKSPACE->independent_squads--;
        ARMY_ORG_WORKSPACE->squad_count--;
    }
    army_org_compact_squad_order();
    army_org_build_independent_squad_list();
}

/*
 * Make every occupied column of legion independent, clear member bit 0x20 and remove the
 * legion from its order and index lists. The caller can rebuild the independent squad list
 * separately.
 */
void army_org_disband_legion(u16 legion)
{
    ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[legion];
    s32 column;
    s32 slot;
    u8 squad;
    u8 member;
    ArmyOrgSquad *squad_row;
    for (column = 0; column < 5; column++) {
        squad = row->squads[column];
        if (squad == 0xFF) {
            continue;
        }
        squad_row = &ARMY_ORG_WORKSPACE->squads[squad];
        squad_row->flags = 0;
        squad_row->legion = 0xFF;
        row->squads[column] = 0xFF;
        /*
         * Every occupied column contributes one here, without checking its old squad flags.
         */
        ARMY_ORG_WORKSPACE->independent_squads++;
        for (slot = 0; slot < 9; slot++) {
            member = squad_row->members[slot];
            if (member != 0xFF) {
                ARMY_ORG_WORKSPACE->members[member].flags &= ~0x20;
            }
        }
    }
    row->count = 0;
    row->number = 0;
    row->flags = 0;
    ARMY_ORG_WORKSPACE->legion_count--;
    army_org_compact_legion_order();
    army_org_build_legion_list();
}

/* Clear bit 0x20 on every occupied cell's member in squad. */
static inline void clear_member_flag_20(u8 squad)
{
    s32 slot;
    for (slot = 0; slot < 9; slot++) {
        u8 member;
        member = ARMY_ORG_WORKSPACE->squads[squad].members[slot];
        if (member != 0xFF) {
            ARMY_ORG_WORKSPACE->members[member].flags &= ~0x20;
        }
    }
}

/*
 * Release the squad at the given legion and column, leaving empty columns alone. This
 * updates both counts and clears the released squad's legion link and member marks.
 */
void army_org_detach_legion_squad(u16 legion, u16 column)
{
    ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[legion];
    u8 squad = row->squads[column];
    u8 next_squad;
    if (squad == 0xFF) {
        return;
    }
    ARMY_ORG_WORKSPACE->squads[squad].flags = 0;
    ARMY_ORG_WORKSPACE->squads[squad].legion = 0xFF;
    row->squads[column] = 0xFF;
    ARMY_ORG_WORKSPACE->independent_squads++;
    /* Only columns 1 and 2 pull a replacement forward, from 3 and 4 respectively. */
    if ((u16)(column - 1) < 2) {
        next_squad = row->squads[column + 2];
        row->squads[column + 2] = 0xFF;
        row->squads[column] = next_squad;
    }
    row->count--;
    clear_member_flag_20(squad);
}

/*
 * Scan the ten live legion rows, set missing squad assignment bits and refresh field_0A on
 * nonempty rows. Compact both order arrays and rebuild both lists. Squad legion indices and
 * individual member flags are unchanged.
 */
void army_org_sync_legion_squad_assignments(void)
{
    s32 legion;
    s32 column;
    ArmyOrgLegion *row;
    ArmyOrgSquad *squad_row;
    u8 squad;
    for (legion = 0; legion < 10; legion++) {
        row = &ARMY_ORG_WORKSPACE->legions[legion];
        if (row->count == 0) {
            continue;
        }
        for (column = 0; column < 5; column++) {
            squad = row->squads[column];
            if (squad == 0xFF) {
                continue;
            }
            squad_row = &ARMY_ORG_WORKSPACE->squads[squad];
            /* Charge the independent count once, when bit 0x08 first becomes set. */
            if (!(squad_row->flags & 8)) {
                ARMY_ORG_WORKSPACE->independent_squads--;
                squad_row->flags |= 8;
            }
        }
        row->field_0A = func_000bd26c((u16)legion);
    }
    army_org_compact_squad_order();
    army_org_compact_legion_order();
    army_org_build_legion_list();
    army_org_build_independent_squad_list();
}

/* === Draft cleanup and squad commit === */

/* Clear bit 0x02 on squads named by draft legion 10. Leave the five references in place. */
void army_org_clear_draft_legion_squad_marks(void)
{
    ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[10];
    s32 column;
    u8 squad;
    for (column = 0; column < 5; column++) {
        squad = legion->squads[column];
        if (squad != 0xFF) {
            ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
            row->flags &= 0xFD;
        }
    }
}

/*
 * Release pending marks and refund soldier groups still referenced by draft 30. This leaves
 * the cell IDs intact. The creation menu resets the draft in phase 12 before reaching this
 * cleanup in phase 99 after a commit.
 */
void army_org_release_draft_squad_members(void)
{
    ArmyOrgSquad *slots = &ARMY_ORG_WORKSPACE->squads[30];
    s32 slot;
    u8 member;
    u8 *flags;
    for (slot = 0; slot < 9; slot++) {
        member = slots->members[slot];
        if (member == 0xFF) {
            continue;
        }
        flags = &ARMY_ORG_WORKSPACE->members[member].flags;
        if (member < 100) {
            if (*flags & 2) {
                *flags &= ~2;
            }
        } else {
            /*
             * Only the 0x42 flag clear depends on bit 0x02. Every occupied soldier cell
             * refunds its HP based count and loses both HP and status.
             */
            if (*flags & 2) {
                *flags &= ~0x42;
            }
            /* Byte +0xC5 from the biased HP table is the reserve byte D_80190F81. */
            ((u8 *)g_player_soldier_hp_table)[0xC5] += army_org_count_soldiers_from_hp(member);
            g_player_soldier_hp_table[member] = 0;
            D_80191010[member] = 0;
        }
    }
}

/*
 * Commit selected to the organization workspace. Selection 30 copies the draft into the
 * first row with an empty leader. Other squad indices use their current row. Both paths
 * account for newly assigned members, update carried item capacity and rebuild the affected
 * lists.
 */
void army_org_commit_squad(s32 selected)
{
    int squad;
    int slot;
    /*
     * Empty legion column selections start at 0x80. This check does not bound ordinary
     * indices to the squad array.
     */
    if (selected >= 0x80) return;
    if (selected == 30) {
        ArmyOrgSquad *draft;
        int item;
        /*
         * The row index and displayed number come from separate searches. The creation menu
         * checks space before either search.
         */
        squad = func_000b8600();
        draft = &ARMY_ORG_WORKSPACE->squads[30];
        draft->number = func_000b8634();
        /*
         * A new squad starts independent, with no saved source and no carried items.
         * Preserve the leader cell and member placement from the draft.
         */
        draft->legion = 0xFF;
        draft->item_count = 0;
        draft->source = 0xFF;
        draft->field_1F = 0;
        draft->field_1E = 0;
        draft->flags = 0;
        draft->field_1D = army_org_get_squad_movement_type(30);
        for (item = 9; item >= 0; item--) {
            draft->items[item] = 0;
        }
        /*
         * bcopy takes the source first. Copy one 0x36 byte row and leave the draft intact.
         */
        bcopy((u8 *)&ARMY_ORG_WORKSPACE->squads[30], (u8 *)&ARMY_ORG_WORKSPACE->squads[(u16)squad], sizeof(ArmyOrgSquad));
        ARMY_ORG_WORKSPACE->independent_squads++;
        ARMY_ORG_WORKSPACE->squad_count++;
    } else {
        squad = selected;
    }
    for (slot = 0; slot < 9; slot++) {
        u8 member = ARMY_ORG_WORKSPACE->squads[(u16)squad].members[slot];
        u8 *flags = &ARMY_ORG_WORKSPACE->members[member].flags;
        /*
         * Skip empty and already assigned cells. Clear bit 0x80 on new assignments while
         * retaining any pending bit 0x02.
         */
        if (member != 0xFF && !(*flags & 8)) {
            *flags &= 0x7F;
            /*
             * Test the soldier flag here. Only a newly assigned ordinary character reduces
             * free_members.
             */
            if (*flags & 0x40) {
                *flags |= 0x48;
            } else {
                *flags |= 8;
                ARMY_ORG_WORKSPACE->free_members--;
            }
            /*
             * In this pass the legion index controls member bit 0x20. Refresh uses the
             * squad assignment bit instead.
             */
            if (ARMY_ORG_WORKSPACE->squads[(u16)squad].legion != 0xFF) {
                *flags |= 0x20;
            }
        }
    }
    /*
     * An existing commander gets one capacity slot per soldier cell plus itself.
     * Recomputing this value alone does not detach excess squads.
     */
    if (selected != 30 && (u8)army_org_is_legion_commander_squad(selected)) {
        int legion = army_org_find_squad_legion((u8)selected);
        ARMY_ORG_WORKSPACE->legions[(u8)legion].capacity = army_org_count_squad_soldier_slots(selected) + 1;
    }
    army_org_update_squad_item_capacity((u16)squad);
    army_org_compact_squad_order();
    /* The builders repopulate index arrays. The counters were adjusted above. */
    army_org_build_free_member_list();
    army_org_build_independent_squad_list();
}

/*
 * Release id during disbanding and rebuild the free list. Skip 0xFF. Soldiers return to
 * reserve and lose HP, status and flags before the assignment check.
 */
static void func_000b77f0(u16 id)
{
    if (id != 0xFF) {
        if (id >= 100) {
            u16 soldiers = army_org_count_soldiers_from_hp(id);
            u16 *hp = &g_player_soldier_hp_table[id];

            *hp = 0;
            D_80191010[id] = 0;
            D_80190F81 += soldiers;
            ARMY_ORG_WORKSPACE->members[id].flags = 0;
        }
        /* Only a previously assigned ordinary member still has bit 0x08 here. */
        if (ARMY_ORG_WORKSPACE->members[id].flags & 8) {
            ARMY_ORG_WORKSPACE->free_members++;
        }
        ARMY_ORG_WORKSPACE->members[id].flags = 0;
        army_org_build_free_member_list();
    }
}

/* === Leader cells and formation exchanges === */

/* Clear workspace member bit 0x04 across the occupied cells of squad. */
static inline void clear_member_flag_4(u16 squad)
{
    s32 slot;
    for (slot = 0; slot < 9; slot++) {
        u8 member;
        member = ARMY_ORG_WORKSPACE->squads[squad].members[slot];
        if (member != 0xFF) {
            ARMY_ORG_WORKSPACE->members[member].flags &= ~4;
        }
    }
}

/* Apply the member bit clear to one squad without changing its formation. */
void army_org_clear_squad_member_flag_04(u16 squad)
{
    clear_member_flag_4(squad);
}

/*
 * Store slot as the leader cell only if occupied. Always recalculate movement. The leader
 * menu performs candidate and commander checks before this write.
 */
void army_org_set_squad_leader_slot(u16 squad, u16 slot)
{
    ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
    if (row->members[slot] != 0xFF) {
        row->leader = slot;
    }
    row->field_1D = army_org_get_squad_movement_type(squad);
}

/*
 * Move or exchange two member bytes in the workspace. Each endpoint can name a squad cell
 * or one of four temporary slots. army_org_validate_member_move checks leader restrictions,
 * large neighbors and the five point budget before the exchange menu calls this writer.
 */
void army_org_swap_workspace_member_slots(u16 first_squad, u16 first_slot, u16 second_squad, u16 second_slot)
{
    u8 moved = 0;
    u8 *first;
    u8 *second;
    ArmyOrgSquad *row;
    u8 member;
    /*
     * Slots 9 through 12 address +0x1A2A through +0x1A2D, just past the first 220 two byte
     * member records. No upper bound is checked here.
     */
    if (first_slot >= 9) {
        first = g_army_org_workspace + (first_slot + 0x1A21);
    } else {
        row = &ARMY_ORG_WORKSPACE->squads[first_squad];
        first = &row->members[first_slot];
        if (row->leader == first_slot) {
            row->leader = second_slot;
            moved = 1;
        }
    }
    if (second_slot >= 9) {
        second = g_army_org_workspace + (second_slot + 0x1A21);
    } else {
        row = &ARMY_ORG_WORKSPACE->squads[second_squad];
        second = &row->members[second_slot];
        /*
         * If the first leader already followed the move, avoid moving it back when the two
         * endpoints share a row.
         */
        if (!moved && row->leader == second_slot) {
            row->leader = first_slot;
        }
    }
    if (*second == 0xFF) {
        *second = *first;
        *first = 0xFF;
    } else {
        member = *first;
        *first = *second;
        *second = member;
    }
    /*
     * Update flags and draw masks on both rows. The exchange menu refreshes movement and
     * item capacity when copying the two edited rows back.
     */
    clear_member_flag_4(first_squad);
    clear_member_flag_4(second_squad);
    army_org_rebuild_formation_draw_masks(first_squad);
    army_org_rebuild_formation_draw_masks(second_squad);
}

/*
 * Move first_slot into an empty second_slot or swap the two cells in squad. Keep the leader
 * attached to the same member and refresh movement and masks. A size 2 member still
 * occupies one ID byte here.
 */
void army_org_swap_squad_formation_slots(s32 squad, s32 first_slot, s32 second_slot)
{
    ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[(u16)squad];
    u8 member = row->members[(u16)second_slot];
    if (member == 0xFF) {
        row->members[(u16)second_slot] = row->members[(u16)first_slot];
        row->members[(u16)first_slot] = 0xFF;
    } else {
        u8 other = row->members[(u16)first_slot];
        row->members[(u16)first_slot] = member;
        row->members[(u16)second_slot] = other;
    }
    if (row->leader == (u16)first_slot) {
        row->leader = second_slot;
    } else if (row->leader == (u16)second_slot) {
        row->leader = first_slot;
    }
    clear_member_flag_4(squad);
    row->field_1D = army_org_get_squad_movement_type((u16)squad);
    army_org_rebuild_formation_draw_masks((u16)squad);
}

/* === Removing and replacing squad members === */

#define RESERVE_COUNT (((u8 *)g_player_soldier_hp_table)[0xC5])
#define MENU_MODE (SQUAD_MENU->mode)
#define MENU_SELECTED_SQUAD (SQUAD_MENU->selected_squad)
#define MENU_COLUMN (((ArmyOrgSelection *)g_army_org_workspace)->legion_slot)
#define MEMBER(squad, slot) (ARMY_ORG_WORKSPACE->squads[squad].members[slot])
#define FLAGS(member) (ARMY_ORG_WORKSPACE->members[member].flags)

/* Clear bit 0x04 on the occupants before changing the selected cell. */
static inline void clear_squad_flags(u16 squad)
{
    s32 slot;
    for (slot = 0; slot < 9; slot++) {
        u8 member = MEMBER(squad, slot);
        if (member != 0xFF) FLAGS(member) &= ~4;
    }
}

/*
 * Release the old member and rebuild the free list. Soldier flags are cleared before the
 * free member count test, as in func_000b77f0.
 */
static inline void remove_member(u16 member)
{
    if (member != 0xFF) {
        if (member >= 100) {
            u16 count = army_org_count_soldiers_from_hp(member);
            g_player_soldier_hp_table[member] = 0;
            /*
             * The byte view at +0x154 from the HP base indexes the soldier status array by
             * ID.
             */
            ((u8 *)g_player_soldier_hp_table + 0x154)[member] = 0;
            D_80190F81 += count;
            FLAGS(member) = 0;
        }
        if (FLAGS(member) & 8) ARMY_ORG_WORKSPACE->free_members++;
        FLAGS(member) = 0;
        army_org_build_free_member_list();
    }
}

/*
 * Edit slot in squad using the mode at +0x182. Mode 0 removes the occupant. The replacement
 * paths stage a member or draw a new soldier group from reserve. Placement checks belong to
 * army_org_check_formation_action, which tests large neighbors and rejects a computed cost
 * of six or more in its mode 2 cost check.
 */
void army_org_apply_squad_member_edit(u16 squad, u16 slot, u16 replacement)
{
    ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
    ArmyOrgMember *replacement_state = &ARMY_ORG_WORKSPACE->members[replacement];
    u8 old_member = MEMBER(squad, slot);
    u8 leader_removed = 0;
    u8 special;
    u16 mode = MENU_MODE;

    /*
     * Only modes outside 0, 1 and 6 take the special path for kind 3. Unpacking sets this
     * kind for a size 2 character.
     */
    if (((mode == 6) | (mode == 0)) || mode == 1) special = 0;
    else special = replacement_state->kind == 3;
    clear_squad_flags(squad);

    if (MENU_MODE == 0) {
        u8 clear_row = 1;
        if (row->flags & 8) {
            u8 index = army_org_find_squad_legion((u8)squad);
            ArmyOrgLegion *assignment = &ARMY_ORG_WORKSPACE->legions[index];
            u16 column = MENU_COLUMN;
            /*
             * Use the selected legion column and compare member IDs before clearing the old
             * cell. Losing the commander disbands the legion.
             */
            if (column == 0) {
                if (row->members[row->leader] == old_member) {
                    army_org_disband_legion(index);
                } else if ((old_member != 0xFF) & (old_member >= 100)) {
                    /*
                     * For a soldier in column zero, trim the selected squad's legion while
                     * the departing ID is still in the formation.
                     */
                    u8 other = army_org_find_squad_legion(MENU_SELECTED_SQUAD);
                    army_org_trim_legion_to_commander_capacity((u8 *)&ARMY_ORG_WORKSPACE->legions[other]);
                }
                army_org_build_legion_list();
                army_org_build_independent_squad_list();
            } else if (row->members[row->leader] == old_member) {
                /*
                 * Losing a subordinate leader detaches only that column. Refresh the legion
                 * fields after any column shift.
                 */
                army_org_detach_legion_squad(index, column);
                assignment->field_0A = func_000bd26c(index);
                assignment->field_0B = army_org_calc_legion_field_0b(index);
                army_org_build_legion_list();
                army_org_build_independent_squad_list();
            }
        }
        /* Removing a soldier preserves field_1F on a surviving squad. */
        if ((old_member != 0xFF) & (old_member >= 100)) clear_row = 0;
        remove_member(old_member);
        MEMBER(squad, slot) = 0xFF;
        /*
         * Squad disbanding tests the cell index. The legion checks above compared occupant
         * IDs.
         */
        if (ARMY_ORG_WORKSPACE->squads[squad].leader == slot) {
            army_org_disband_squad(squad);
            leader_removed++;
        } else if (clear_row) {
            ARMY_ORG_WORKSPACE->squads[squad].field_1F = 0;
        }
    } else if (special) {
        remove_member(old_member);
        MEMBER(squad, slot) = replacement;
        /* The kind 3 path preserves existing flags when setting bits 0x80 and 0x02. */
        replacement_state->flags |= 0x82;
    } else {
        remove_member(old_member);
        /*
         * A zero replacement on this path requests a soldier group. The mode 2 formation
         * check rejects an empty reserve separately.
         */
        if (replacement == 0) {
            u8 member = func_000b86c4();
            u16 soldiers;
            u8 *reserve_count = &RESERVE_COUNT;

            MEMBER(squad, slot) = member;
            /* 0xC2 combines the soldier bit 0x40 with the pending marks 0x82. */
            FLAGS(member) = 0xC2;
            soldiers = *reserve_count < 3 ? *reserve_count : 3;
            RESERVE_COUNT = *reserve_count - soldiers;
            /*
             * Three soldiers get maximum HP. For smaller groups divide first, discarding
             * any remainder before multiplying by the soldiers taken.
             */
            if (soldiers == 3) {
                g_player_soldier_hp_table[member] = D_80190F82.pool.maximum;
            } else {
                g_player_soldier_hp_table[member] = soldiers * (D_80190F82.pool.maximum / 3U);
            }
            D_80191010[member] = 0;
        } else {
            MEMBER(squad, slot) = replacement;
            /*
             * An ordinary replacement overwrites the flags byte. Only mode 2 also clears
             * field_1F here.
             */
            replacement_state->flags = 0x82;
            if (MENU_MODE == 2) ARMY_ORG_WORKSPACE->squads[squad].field_1F = 0;
        }
    }
    /*
     * Skip the capacity, movement and drawing updates if the leader cell disbanded the
     * squad.
     */
    if (!leader_removed) {
        army_org_update_squad_item_capacity(squad);
        row->field_1D = army_org_get_squad_movement_type(squad);
        army_org_rebuild_formation_draw_masks(squad);
    }
}

/* === Derived squad properties and row copies === */

/*
 * Refresh squad after a formation or class change without allocating a row or adjusting
 * roster counts. Recompute movement before querying the containing legion, then reconcile
 * member flags, item assignments and draw masks.
 *
 * For both movement and capacity queries, the primary class supplies the field if its
 * related_class_id matches the secondary ID. Otherwise the secondary class supplies it.
 */
void army_org_refresh_squad(u16 squad)
{
    ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
    int slot;
    /*
     * The first five occupied cells supply class movement bytes (+0x2C). Soldiers use
     * character record zero and unused inputs are zero. army_resolve_squad_movement_type
     * takes the first of seven D_80186FBC entries present in those inputs, including zero.
     * A miss returns 7.
     */
    row->field_1D = army_org_get_squad_movement_type(squad);
    if (row->flags & 8) {
        u8 legion = army_org_find_squad_legion((u8)squad);
        /*
         * func_000bd26c passes five squad movement bytes with zero for empty columns.
         * field_0B is 11 minus occupied columns, counted directly from the row.
         */
        ARMY_ORG_WORKSPACE->legions[legion].field_0A = func_000bd26c(legion);
        ARMY_ORG_WORKSPACE->legions[legion].field_0B = army_org_calc_legion_field_0b(legion);
        /* Only the squad in column zero contributes soldier groups to legion capacity. */
        if ((u8)army_org_is_legion_commander_squad(squad)) {
            int commander_legion = army_org_find_squad_legion((u8)squad);
            ARMY_ORG_WORKSPACE->legions[(u8)commander_legion].capacity = army_org_count_squad_soldier_slots(squad) + 1;
        }
    }
    for (slot = 0; slot < 9; slot++) {
        u8 member = row->members[slot];
        if (member != 0xFF) {
            u8 *flags = &ARMY_ORG_WORKSPACE->members[member].flags;
            /*
             * Mirror the squad's legion assignment bit 0x08 into each occupant's bit 0x20.
             */
            if (row->flags & 8) {
                *flags |= 0x20;
            } else {
                *flags &= ~0x20;
            }
        }
    }
    /*
     * Sum class item capacity (+0x47) once per occupied cell, using class pair (1, 1) for
     * ID zero and soldiers. item_count receives the sum without a ten slot clamp. The
     * updater copies nonzero IDs forward and releases assignments from capacity through
     * slot 9. Copy sources remain in place, so [0, A] can become [A, A] at capacity two.
     */
    army_org_update_squad_item_capacity(squad);
    army_org_rebuild_formation_draw_masks(squad);
}

/* Copy squad i to scratch row 31. Member flags, reserve and stock live outside the copy. */
void army_org_copy_squad_to_slot_31(u16 i)
{
    bcopy(&ARMY_ORG_WORKSPACE->squads[i], &ARMY_ORG_WORKSPACE->squads[31], sizeof(ArmyOrgSquad));
}

/* Restore row 31 into squad i without recomputing counters or derived fields. */
void army_org_copy_squad_from_slot_31(u16 i)
{
    bcopy(&ARMY_ORG_WORKSPACE->squads[31], &ARMY_ORG_WORKSPACE->squads[i], sizeof(ArmyOrgSquad));
}

/*
 * Reset the row selected by the low byte of squad and rebuild its masks. Leave number and
 * field_1F unchanged. This initializer does no member refunds or inventory accounting.
 */
void army_org_reset_squad_slots(u16 squad)
{
    u8 sq = (u8)squad;
    ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[sq];
    s32 k;
    q->flags = 0;
    q->legion = 0xFF;
    q->leader = 0xFF;
    q->source = 0xFF;
    q->item_count = 0;
    q->field_1E = 0;
    q->field_1D = 0;
    /* Member cells use 0xFF for empty. The ten halfword item slots use zero. */
    for (k = 0; k < 9; k++) {
        q->members[k] = 0xFF;
    }
    for (k = 0; k < 10; k++) {
        q->items[k] = 0;
    }
    army_org_rebuild_formation_draw_masks(sq);
}

/*
 * Initialize draft legion 10 with field_07 set to 1, no source, zero count and capacity,
 * and five empty columns. This leaves number, flags and field_0A untouched.
 */
void army_org_init_draft_legion_slots(void)
{
    ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
    s32 empty_slot;
    u8 *cursor = (u8 *)&workspace->legions[10] + ARMY_ORG_LEGION_SQUAD_SLOTS - 1;
    s32 slot;

    workspace->legions[10].field_07 = 1;
    workspace->legions[10].capacity = 0;
    workspace->legions[10].count = 0;
    workspace->legions[10].source = ARMY_ORG_EMPTY_SLOT;
    workspace->legions[10].field_0B = 0;
    empty_slot = ARMY_ORG_EMPTY_SLOT;
    workspace->legions[10].field_0C = 0;
    /* KMC keeps the squad field offset in the store instruction. */
    for (slot = ARMY_ORG_LEGION_SQUAD_SLOTS - 1; slot >= 0; slot--) {
        cursor[ARMY_ORG_OFFSETOF(ArmyOrgLegion, squads)] = empty_slot;
        cursor--;
    }
}

/* === Squad allocation and soldier counts === */

/* Return the first row with an empty leader in 0 through 29, or 30 if all are occupied. */
static u8 func_000b8600(void)
{
    ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
    s32 index;
    for (index = 0; index < 30; index++) {
        if (workspace->squads[index].leader == 0xFF) {
            break;
        }
    }
    return index;
}

/* Return the smallest unused squad number starting at one, or 31 if all are taken. */
static u8 func_000b8634(void)
{
    u8 used[30];
    s32 index;
    bzero(used, sizeof(used));
    for (index = 0; index < 30; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        if (squad->leader != 0xFF) {
            /* Occupied rows are expected to carry numbers in the range 1 through 30. */
            used[squad->number - 1] = 1;
        }
    }
    for (index = 0; index < 30; index++) {
        if (used[index] == 0) {
            break;
        }
    }
    return index + 1;
}

/*
 * Return the first zero halfword's index plus 100. Exhausting all 120 slots yields 220,
 * outside the soldier ID range, with no separate failure result.
 */
static u8 func_000b86c4(void)
{
    s32 i;
    for (i = 0; i < 120; i++) {
        if (g_func_001957D0_normal_slots[i] == 0) {
            break;
        }
    }
    return i + 100;
}

/*
 * Convert member HP to a reserve refund of one to three soldiers. For a positive step,
 * divide HP by floor(maximum HP / 3), round up and clamp to 1 through 3. The initial
 * subtraction counts one even at zero HP, where func_00040FF4 returns zero.
 */
u16 army_org_count_soldiers_from_hp(u8 member)
{
    /* Retail reserves an eight-byte leaf frame without accessing it. */
    u8 frame_padding[8];
    u16 step = D_80190F82.pool.maximum / 3U;
    s32 remaining = g_player_soldier_hp_table[member];
    u16 groups = 0;

    /* A zero step still terminates here. Positive HP then gives three iterations. */
    do {
        remaining -= step;
        groups++;
    } while ((remaining > 0) & (groups < 3U));
    if (groups > 3U) groups = 3;
    return groups;
}

/* === Direction cursor and panel setup === */

/*
 * Set the direction marker enable byte and retain the previous coordinates when disabled.
 */
void army_org_set_direction_cursor(signed short x, signed short y, signed char enabled)
{
    SquadMenu *state = (SquadMenu *)g_army_org_workspace;

    state->enabled = enabled;
    if (enabled & 0xFF) {
        state->x = x;
        state->y = y;
    }
}

/* Open three choices at the source's target corner and copy the initial choice. */
void army_org_open_three_choice_window(u8 *source)
{
    s32 x = ((ArmyOrgWindow *)source)->target[2];
    s32 y = ((ArmyOrgWindow *)source)->target[3];
    s16 index = army_org_open_animated_window(4, 0x12, army_org_draw_three_choice_dialog, x - 12, y - 8, x - 4, y + 8, x - 0x54, y - 0x24,
                                     x - 4, y + 0x10);
    ARMY_ORG_WINDOWS->windows[index].field_E7 = ((ArmyOrgWindow *)source)->field_E7;
}

/* Open two choices at the source's target corner and copy the initial choice. */
void army_org_open_two_choice_window(u8 *source)
{
    s32 x = ((ArmyOrgWindow *)source)->target[2];
    s32 y = ((ArmyOrgWindow *)source)->target[3];
    s16 index = army_org_open_animated_window(4, 0x12, army_org_draw_two_choice_dialog, x - 12, y - 8, x - 4, y + 8, x - 0x3E, y - 0x10,
                                     x - 4, y + 0x10);
    ARMY_ORG_WINDOWS->windows[index].field_E7 = ((ArmyOrgWindow *)source)->field_E7;
}

/* Set panel zero's equipment callback and target edges. */
void army_org_show_equipment_member_panel(void)
{
    army_org_transition_window_callback(army_org_find_window(0), army_org_draw_member_detail_panel, 0x18, 0x14, 0x128, 0x8A);
}

/* Close panel 2 and return panel zero to the current selection bounds. */
void army_org_restore_selection_panel(void)
{
    s16 left;
    s16 top;
    s16 right;
    s16 bottom;
    u8 *window = army_org_find_window(0);
    army_org_get_selection_panel_bounds(&left, &top, &right, &bottom);
    army_org_close_window_by_id(2);
    army_org_transition_window_callback(window, army_org_draw_selection_summary, left, top, right, bottom);
}

/* If panel zero exists, set up two comparison panels measuring 130 by 48. */
void army_org_show_member_comparison_panels(void)
{
    u8 *window = army_org_find_window(0);
    if (window != 0) {
        army_org_transition_window_callback(window, army_org_draw_formation_member_panel, (s16)((ArmyOrgWindow *)window)->current[0], (s16)((ArmyOrgWindow *)window)->current[1],
                                 (s16)(((ArmyOrgWindow *)window)->current[0] + 0x82), (s16)(((ArmyOrgWindow *)window)->current[1] + 0x30));
        army_org_open_animated_window(2, 10, army_org_draw_formation_target_panel, 0x120, 0x14, 0x128, 0x1C, 0xA6, 0x14, 0x128, 0x44);
    }
}

/* Create panel zero at the selection bounds for the current view. */
void army_org_create_selection_panel(void)
{
    s16 left, top, right, bottom;
    army_org_get_selection_panel_bounds(&left, &top, &right, &bottom);
    army_org_create_window(0, 10, army_org_draw_selection_summary, left, top, right, bottom);
}

/* Expand an existing selection panel to the member preview bounds. */
void army_org_expand_member_preview(void)
{
    s16 left;
    s16 top;
    s16 right;
    s16 bottom;
    u8 *window = army_org_find_window(0);
    if (window != 0) {
        army_org_get_member_preview_bounds(&left, &top, &right, &bottom);
        army_org_fade_in_alternate_window_callback(window, army_org_draw_selection_with_member_stats, army_org_draw_member_stats_and_portraits, left, top, right, bottom);
    }
}

/* Collapse the preview and set the start rectangle to the restored selection bounds. */
void army_org_collapse_member_preview(void)
{
    s16 left;
    s16 top;
    s16 right;
    s16 bottom;
    u8 *window = army_org_find_window(0);
    if (window != 0) {
        army_org_get_selection_panel_bounds(&left, &top, &right, &bottom);
        army_org_fade_out_pending_window_callback(window, army_org_draw_selection_summary, army_org_draw_member_stats_and_portraits, left, top, right, bottom);
        army_org_set_window_start_bounds(window, left, top, right, bottom);
    }
}

/* Request a refresh of panel zero at the current selection bounds if present. */
void army_org_refresh_selection_panel(void)
{
    u8 *window = army_org_find_window(0);
    s16 left, top, right, bottom;
    if (window != 0) {
        army_org_get_selection_panel_bounds(&left, &top, &right, &bottom);
        army_org_crossfade_current_window_callback(window, left, top, right, bottom);
    }
}

/* Open status windows 0x15 and 6, adding 0x10 if either extra check succeeds. */
void army_org_open_menu_status_windows(void)
{
    s16 option;
    s32 x;
    /*
     * The legion menu flag selects a right edge of 0x128 instead of 0xE8 for window 0x15.
     */
    option = army_org_get_legion_menu_flag() & 0xFF;
    x = 0xE8;
    if (option) {
        x = 0x128;
    }
    army_org_open_animated_window(0x15U, 0xAU, army_org_draw_army_totals, 0x60, -8, 0xE0, 0, 0x18, 0x18, (s16)x, 0x34);
    army_org_open_animated_window(6U, 0xAU, army_org_draw_sale_goth_balance, 0x18, 0xD8, 0x20, 0xE0, 0x18, 0xC8, 0x6E, 0xE0);
    if ((D_801936E0 != 0) || (event_flag_test(0xB) != 0)) {
        army_org_open_animated_window(0x10U, 8U, army_org_draw_right_aligned_name_banner, 0x128, 0xF0, 0x124, 0xF4, 0x114, 0xC8, 0x128, 0xE0);
    }
}

/* Open action window 0x11 only if it is absent. */
void army_org_ensure_action_window(void)
{
    if (army_org_find_window(0x11) == 0) {
        army_org_open_animated_window(0x11, 8, army_org_draw_selected_entry_banner, 0x144, 0xC8, 0x148, 0xE0, 0xD0, 0xC8, 0x128, 0xE0);
    }
}
