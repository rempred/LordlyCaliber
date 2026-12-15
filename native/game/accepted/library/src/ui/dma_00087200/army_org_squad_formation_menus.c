/*
 * Army organization squad creation, member placement and cell swaps.
 * SquadMenu overlays the workspace. Phase is at +0x122, operation at
 * +0x182, member and squad at +0x18A and +0x18C, and the current and
 * saved cells at +0x19A and +0x19C. ArmyOrgSquad rows start at +0x117C.
 * Row 30 holds the draft during creation and a copy during editing.
 *
 * A squad has nine positions. Its leader byte indexes members[], where
 * 0xFF means empty. army_org_unpack_workspace expands five packed member
 * and position pairs. On the way out, func_000c1d68 puts the leader in
 * pair zero and packs the rest in cell order. To change capacity, check
 * that format, the cost test in army_org_check_formation_action, the
 * cursor markers and the five inputs to the movement resolver together.
 */
#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_window.h"
#include "game/army_org_window_calls.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/menu_cursor_stack.h"

extern u8 D_801939D4;
extern u8 D_80190F81;
extern u8 D_801939D5;

void army_org_draw_squad_formation_preview(s32 unused, s32 window_address, u8 page);
void army_org_draw_selection_summary(s32 unused, s32 window_address, u8 page);
void army_org_reset_squad_slots(u16 squad);
void army_org_show_message(s32 message);
void guTranslate(void *matrix, float x, float y, float z);
void func_000BA2C0(s32 type, s32 mode);
u8 *army_org_find_window(s32 id);
void army_org_create_selection_panel(void);
void army_org_clear_member_flags(s32 clear, s32 keep);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_show_member_comparison_panels(void);
void army_org_close_window_by_id(s32 id);
void army_org_get_selection_panel_bounds(s16 *x, s16 *y, s16 *w, s16 *h);
void army_org_transition_window_callback(u8 *slot, ArmyOrgWindowCallback draw, s32 left, s32 top, s32 right, s32 bottom);
void army_org_rebuild_formation_draw_masks(s32);
void army_org_move_formation_cursor(s32 selection);
s32 army_org_count_occupied_formation_slots(u16 squad);
void army_org_commit_squad(s32 selected);
void army_org_refresh_formation_menu_marker(u16 squad);
void army_org_update_primary_selection(u8 first, u8 second);
s32 army_org_read_menu_direction(void);
void army_org_update_squad_slot_marker(u8);
void army_org_apply_squad_member_edit(u16 squad, u16 slot, u16 replacement);
void func_000c4a40(void *object, s32 request);
void army_org_swap_squad_formation_slots(s32 squad, s32 from, s32 to);
void army_org_release_draft_squad_members(void);
void army_org_reset_menu_after_action(void);
u16 army_org_count_available_squad_leaders(void);
u8 army_org_check_formation_action(u8 *message);
void army_org_clear_squad_flags(s32 clear, s32 keep);
void army_org_clear_squad_member_flag_04(u16 squad);
s32 army_org_find_squad_legion(s32 squad);
u8 army_org_count_legion_squads(u8 legion);
s32 func_000bd26c(s32 legion);
s32 army_org_calc_legion_field_0b(s32 legion);
void army_org_compact_squad_order(void);
void army_org_compact_legion_order(void);
void army_org_build_legion_list(void);
u16 army_org_build_independent_squad_list(void);

#define MENU g_army_org_workspace

typedef struct {
    u8 reserved_00[0x97];
    s8 field_97;
    u8 reserved_98[2];
    s8 field_9A;
    u8 field_9B;
    u8 reserved_9C[2];
    u8 field_9E;
    u8 reserved_9F;
    u8 field_A0;
    u8 reserved_A1;
    s8 field_A2;
    u8 reserved_A3[0x122 - 0xA3];
    u16 phase;
    u8 reserved_124[0x130 - 0x124];
    s16 field_130;
    u8 reserved_132[2];
    ArmyOrgSelectionCursor lists[2];
    u8 reserved_174[0x182 - 0x174];
    u16 field_182;
    u8 reserved_184[2];
    u16 saved_row;
    u8 reserved_188[2];
    u16 member;
    u16 squad;
    u8 reserved_18E[0x19A - 0x18E];
    u16 formation_slot;
    u16 swap_slot;
    u8 reserved_19E[0x609 - 0x19E];
    s8 field_609;
    u8 reserved_60A[0x10A9 - 0x60A];
    s8 field_10A9;
    u8 reserved_10AA[2];
    s32 field_10AC;
    u8 reserved_10B0[9];
    s8 field_10B9;
    u8 reserved_10BA[2];
    s32 field_10BC;
    u8 reserved_10C0[4];
    s16 field_10C4;
    s16 field_10C6;
} SquadMenu;

#define SQUAD_MENU ((SquadMenu *)g_army_org_workspace)

/* === Create a squad === */
/* Separate current and next pointers preserve the workspace reloads on KMC. */

/*
 * Build row 30 in stages. Choose and place the leader first, then edit
 * the draft from the operation list. Back on that list finishes a nonempty
 * squad. Back during cell selection abandons just the pending choice.
 */
void army_org_update_squad_creation_menu(void)
{
    s16 window_x;
    s16 window_y;
    s16 window_w;
    s16 window_h;
    u8 selection_message;
    u8 slot_message;
    s16 selected_member;
    s16 phase;
    s16 current_member;
    u8 *window;
    u8 *workspace;
    s32 selection_result;
    s32 slot_result;
    s32 swap_result;
    s32 member_index;
    s32 message_code;
    s32 panel_mode;
    s32 keep_window;
    s32 skip_close;
    s32 check;
    u8 *member_flags;
    s32 selection;
    s32 list_mode;
    SquadMenu *state;
    u8 *panel;
    u8 slot_member;
    CharacterRecord56 *character;
    ArmyOrgSquad *squad;

    phase = (s16)SQUAD_MENU->phase;
    switch (phase) {
    case 0:
        army_org_reset_squad_slots(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        /* The creation gate is 29 squads. The separate value 30 indexes the draft. */
        if (ARMY_ORG_WORKSPACE->squad_count >= 0x1D) {
            SQUAD_MENU->phase = 99;
            army_org_show_message(0x4000B);
            return;
        }
        /*
         * The initial scan needs a character with a secondary class, leadership,
         * availability and neither member flag in 0x0A. Confirm checks again below.
         */
        if (army_org_count_available_squad_leaders() == 0) {
            SQUAD_MENU->phase = 99;
            army_org_show_message(0x40011);
            return;
        }
        guTranslate(MENU + 0x1B0, 52.5f, -12.5f, 0.0f);
        SQUAD_MENU->phase++;
        army_org_show_message(0x50000);
        return;

    case 1:
        SQUAD_MENU->lists[0].active = 2;
        func_000BA2C0(0, 2);
        SQUAD_MENU->field_130 = 2;
        SQUAD_MENU->squad = ARMY_ORG_PLAYER_SQUAD_LIMIT;
        army_org_reset_squad_slots(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        SQUAD_MENU->phase++;
        /* fall through */
    case 2:
        /* Use the same leader checks for list marks and both confirmations. */
        army_org_update_selection_list_flags(0U, 0x160, 3);
        {
            SquadMenu *current;
            SquadMenu *next;
            current = SQUAD_MENU;
            current->field_10A9 = 5;
            next = SQUAD_MENU;
            current->field_10AC = 0x309;
            current->field_10C4 = 1;
            next->field_9A = 0;
        }
        if (army_org_find_window(0) == 0) {
            army_org_create_selection_panel();
        }
        army_org_update_list_selection(0, 0U, 2U);
        SQUAD_MENU->phase++;
        army_org_push_menu_state(0xA, 0, 0);
        return;

    case 3:
        if (D_800E8100 & 0x1000) {
            selected_member = (s16)SQUAD_MENU->member;
            if (selected_member == ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(7);
                return;
            }
            D_801939D4 = (u8) selected_member;
            panel = MENU + 0x610;
            panel_mode = 0;
            func_000c4a40(panel, panel_mode);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_clear_member_flags(0x80, 2);
            SQUAD_MENU->phase = 99;
            return;
        }
        if (D_800E8100 & 0x8000) {
            if (SQUAD_MENU->lists[0].page != 2) {
                army_org_play_sound_effect(7);
                return;
            }
            selection = (u8)SQUAD_MENU->member;
            /*
             * Mode 3 requires leadership, clear flags 0x08 and 0x02 and an
             * available character. Mask 0x160 also bars ID zero and Soldier IDs.
             */
            selection_result = army_org_check_member_selection(selection, 0x160U, 3U);
            switch (selection_result) {
            case -1:
                army_org_play_sound_effect(6);
                ARMY_ORG_WORKSPACE->members[selection & 0xFF].flags = 1;
                {
                    SquadMenu *current;
                    SquadMenu *next;
                    current = SQUAD_MENU;
                    current->field_9A = 1;
                    next = SQUAD_MENU;
                    /* Start the movable cursor on cell 4 at the center of the grid. */
                    current->formation_slot = 4U;
                    next->field_10A9 = 9;
                }
                SQUAD_MENU->field_97 = 1;
                army_org_set_direction_cursor(0x11A, 0xB4, 1);
                {
                    SquadMenu *current;
                    SquadMenu *next;
                    current = SQUAD_MENU;
                    current->field_10B9 = 5;
                    next = SQUAD_MENU;
                    current->field_10BC = 0x309;
                    current->field_10C6 = 1;
                    next->field_130 = 0x12;
                }
                army_org_open_animated_window(0x12U, 0xAU, army_org_draw_squad_formation_preview, 0x18, 0xD8, 0x20, 0xE0, 0x18, 0xA9, 0xB4, 0xE0);
                SQUAD_MENU->field_A2 = 1;
                army_org_show_member_comparison_panels();
                SQUAD_MENU->phase++;
                army_org_push_menu_state(0xA, 0, 0);
                return;
            case 10:
                army_org_show_message(0x40078);
                return;
            case 6:
            case 7:
            case 9:
                army_org_show_message(0x4000F);
                return;
            default:
                return;
            }
        }
        army_org_update_primary_selection(0U, 0U);
        return;

    case 4:
        if (D_800E8100 & 0x1000) {
            panel = MENU;
            if (((SquadMenu *)panel)->squad >= 0x80U) {
                army_org_play_sound_effect(7);
                return;
            }
            panel += 0x610;
            panel_mode = 0xA;
            func_000c4a40(panel, panel_mode);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        /* No leader cell has been written yet. Restore the member list. */
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            {
                SquadMenu *current;
                SquadMenu *next;
                current = SQUAD_MENU;
                current->field_10A9 = 5;
                next = SQUAD_MENU;
                current->field_10AC = 0x309;
                current->field_10C4 = 1;
                next->field_9A = 0;
                {
                    SquadMenu *flags = SQUAD_MENU;
                    next->field_10C6 = 0;
                    flags->field_97 = 0;
                }
            }
            army_org_set_direction_cursor(0, 0, 0);
            SQUAD_MENU->field_130 = 2;
            army_org_close_window_by_id(0x12);
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&window_x, &window_y, &window_w, &window_h);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, window_x, window_y, window_w, window_h);
            SQUAD_MENU->phase--;
            army_org_push_menu_state(0x11, 0, 0);
            return;
        }
        if (D_800E8100 & 0x8000) {
            /* Revalidate at placement because cursor input can also change the chosen member. */
            slot_result = army_org_check_member_selection((u8)SQUAD_MENU->member, 0x160U, 3U);
            switch (slot_result) {
            case -1:
                army_org_play_sound_effect(6);
                workspace = MENU;
                selection = (u8) ((SquadMenu *)workspace)->member;
                squad = &((ArmyOrgWorkspace *)workspace)->squads[((SquadMenu *)workspace)->squad];
                /* Store the member ID in the cell and the cell index in leader. */
                squad->members[((SquadMenu *)workspace)->formation_slot] = selection;
                member_index = selection & 0xFF;
                squad->leader = (u8)SQUAD_MENU->formation_slot;
                member_flags = &((ArmyOrgWorkspace *)workspace)->members[member_index].flags;
                character = &g_player_character_records[member_index];
                army_org_set_direction_cursor(0, 0, 0);
                /*
                 * Seed field_1D with the leader's movement. Later edits collect up to
                 * five class movement codes in cell order, using character row zero for
                 * Soldiers and zero padding. army_resolve_squad_movement_type returns
                 * the first of seven D_80186FBC entries present in those inputs, else 7.
                 */
                squad->field_1D = class_get_movement_type(character->record.primary_class_id,
                    character->record.secondary_class_id);
                army_org_clear_member_flags(0x80, 2);
                /* Member zero is the reserve choice. Mark it with 0x80 only when the pool is empty. */
                ARMY_ORG_WORKSPACE->members[0].flags = (u8)((D_80190F81 == 0) << 7);
                /* Bits 0x80 and 0x02 mark the chosen leader before assignment at commit. */
                *member_flags = 0x82;
                selection = SQUAD_MENU->squad;
                army_org_rebuild_formation_draw_masks(selection);
                SQUAD_MENU->field_9A = 0;
                SQUAD_MENU->field_10A9 = 0;
                SQUAD_MENU->field_10C6 = 0;
                SQUAD_MENU->field_10B9 = 0;
                window = army_org_find_window(0);
                army_org_get_selection_panel_bounds(&window_x, &window_y, &window_w, &window_h);
                army_org_close_window_by_id(2);
                army_org_transition_window_callback(window, army_org_draw_selection_summary, window_x, window_y, window_w, window_h);
                SQUAD_MENU->phase++;
                army_org_push_menu_state(0x11, 0, 0);
                return;
            case 6:
            case 7:
            case 9:
                army_org_show_message(0x4000F);
                return;
            default:
                return;
            }
        }
        army_org_move_formation_cursor(SQUAD_MENU->squad);
        if (army_org_read_menu_direction() >= 0) {
            return;
        }
        army_org_update_primary_selection(0U, 1U);
        army_org_update_squad_slot_marker((u8)SQUAD_MENU->squad);
        return;

    case 5:
        if (SQUAD_MENU->field_9E != 0) {
            SQUAD_MENU->field_9E = 0U;
            army_org_show_message(0x50001);
        }
        SQUAD_MENU->lists[0].active = 0xC2;
        SQUAD_MENU->field_130 = 0xD2;
        SQUAD_MENU->field_10AC = 0x309;
        SQUAD_MENU->field_10C4 = 1;
        SQUAD_MENU->phase++;
        return;

    /* === Draft operations === */
    case 6:
        if (D_800E8100 & 0x1000) {
            current_member = (s16)SQUAD_MENU->member;
            if (current_member == 0xFF) {
                army_org_play_sound_effect(7);
                return;
            }
            panel = MENU + 0x610;
            if (SQUAD_MENU->lists[0].page < 2U) {
                army_org_play_sound_effect(7);
                return;
            }
            D_801939D4 = (u8) current_member;
            panel_mode = 0;
            func_000c4a40(panel, panel_mode);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        /* Back here finishes creation. An empty row skips both commit and the leader message. */
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            SQUAD_MENU->field_10A9 = 0;
            SQUAD_MENU->field_10C4 = 0;
            SQUAD_MENU->phase = 12;
            army_org_set_direction_cursor(0, 0, 0);
            if (army_org_count_occupied_formation_slots(ARMY_ORG_PLAYER_SQUAD_LIMIT) == 0) {
                return;
            }
            SQUAD_MENU->field_A0 |= 0x80;
            /*
             * Commit copies row 30 to a free player row, assigns a number and
             * increments independent and total squads. Only newly assigned
             * ordinary members reduce the free member count.
             */
            army_org_commit_squad(0x1E);
            squad = &ARMY_ORG_WORKSPACE->squads[ARMY_ORG_PLAYER_SQUAD_LIMIT];
            D_801939D4 = squad->members[squad->leader];
            army_org_show_message(0x5001B);
            return;
        }
        if (D_800E8100 & 0x8000) {
            /* Page 0 removes, page 1 swaps and page 2 places a member. */
            list_mode = SQUAD_MENU->lists[0].page;
            if (list_mode == 1) {
                army_org_play_sound_effect(6);
                army_org_set_direction_cursor(0, 0, 0);
                SQUAD_MENU->phase = 9;
                return;
            }
            if (list_mode == 2) {
                /*
                 * Mode 8 checks reserve stock for ID zero and rejects flags 0x0A.
                 * Ordinary additions do not need the leader check from phase 3.
                 */
                check = army_org_check_member_selection((u8)SQUAD_MENU->member, 0x100U, 8U);
            } else {
                check = -1;
            }
            switch (check) {
            case -1:
                army_org_play_sound_effect(6);
                {
                    SquadMenu *current;
                    SquadMenu *next;
                    current = SQUAD_MENU;
                    current->field_9A = 1;
                    next = SQUAD_MENU;
                    current->formation_slot = 4U;
                    next->field_10BC = 0x309;
                    next->field_10C6 = 1;
                }
                if (SQUAD_MENU->lists[0].page == 0) {
                    SQUAD_MENU->field_10C4 = 0;
                    SQUAD_MENU->field_10B9 = 2;
                    army_org_set_direction_cursor(0, 0, 0);
                } else {
                    SQUAD_MENU->lists[0].active = 2;
                    SQUAD_MENU->field_130 = 0x12;
                    SQUAD_MENU->field_10A9 = 9;
                    army_org_set_direction_cursor(0x11A, 0xB4, 1);
                    SQUAD_MENU->field_10B9 = 0;
                }
                SQUAD_MENU->field_A2 = 1;
                /* The marker previews the current cell. Confirmation uses the formation validator. */
                army_org_refresh_formation_menu_marker(ARMY_ORG_PLAYER_SQUAD_LIMIT);
                army_org_show_member_comparison_panels();
                SQUAD_MENU->phase++;
                army_org_push_menu_state(0x11, 0, 0);
                return;
            case 9:
                army_org_show_message(0x40073);
                return;
            case 10:
                army_org_play_sound_effect(7);
                return;
            default:
                return;
            }
        }
        army_org_update_primary_selection(0U, 0U);
        return;

    case 7:
        if (D_800E8100 & 0x1000) {
            func_000c4a40(MENU + 0x610, 0xA);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&window_x, &window_y, &window_w, &window_h);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, window_x, window_y, window_w, window_h);
            army_org_set_direction_cursor(0, 0, 0);
            SQUAD_MENU->field_9A = 0;
            SQUAD_MENU->field_10A9 = 0;
            SQUAD_MENU->field_10C6 = 0;
            SQUAD_MENU->phase = 5;
            army_org_push_menu_state(0x11, 0, 0);
            return;
        }
        if (D_800E8100 & 0x8000) {
            /*
             * Placement rejects duplicates. Add the incoming cost to the current
             * cost and subtract the cost of any displaced occupant. Size 2 costs
             * two, other sizes one. Six or more fails, so one large member and
             * three ordinary members already fill the budget.
             *
             * The neighbor mask D_801EF474 selects offsets in D_801EF480.
             * A large arrival needs clearance, and any arrival must avoid a
             * large neighbor. The moving member is excluded from these checks.
             */
            selection_message = 0;
            if (!army_org_check_formation_action(&selection_message)) {
                if (selection_message != 0) {
                    army_org_show_message(selection_message | 0x40000);
                    return;
                }
                army_org_play_sound_effect(7);
                return;
            }
            /*
             * A nonzero return can still carry a blocking message. Map the
             * commander Soldier and leadership cases to menu message suffixes.
             */
            if (selection_message & 0x80) {
                message_code = selection_message & 0xFF;
                switch (message_code) {
                case 0x80:
                    selection_message = 0x59;
                    break;
                case 0x81:
                    selection_message = 0x75;
                    break;
                }
                army_org_show_message(selection_message | 0x40000);
                return;
            }
            army_org_play_sound_effect(0);
            SQUAD_MENU->phase++;
            return;
        }
        army_org_move_formation_cursor(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        if (SQUAD_MENU->lists[0].page == 0) {
            return;
        }
        if (army_org_read_menu_direction() >= 0) {
            return;
        }
        army_org_update_primary_selection(0U, 1U);
        army_org_update_squad_slot_marker((u8)SQUAD_MENU->squad);
        return;

    case 8:
        keep_window = 0;
        /*
         * Mode 0 removes. For a reserve addition, the edit helper takes up
         * to three Soldiers into one cell. Three give full HP, otherwise HP
         * is the number taken times the integer third of maximum HP.
         */
        army_org_apply_squad_member_edit(SQUAD_MENU->squad, SQUAD_MENU->formation_slot, SQUAD_MENU->member);
        /* Losing every occupant restarts leader choice. Removal can otherwise stay on the grid. */
        if (army_org_count_occupied_formation_slots(SQUAD_MENU->squad) == 0) {
            army_org_close_window_by_id(0x12);
            SQUAD_MENU->phase = 1;
            army_org_show_message(0x50000);
        } else {
            state = SQUAD_MENU;
            if (state->field_182 == 0) {
                keep_window = 1;
                state->phase--;
            } else {
                army_org_clear_member_flags(0x80, 2);
                ARMY_ORG_WORKSPACE->members[0].flags = (u8)((D_80190F81 == 0) << 7);
                state = SQUAD_MENU;
                state->phase = 5;
            }
        }
        skip_close = keep_window & 0xFF;
        if (skip_close != 0) {
            return;
        }
        SQUAD_MENU->field_9A = 0;
        SQUAD_MENU->field_10A9 = 0;
        army_org_set_direction_cursor(0, 0, 0);
        SQUAD_MENU->field_10B9 = 0;
        SQUAD_MENU->field_10C6 = 0;
        window = army_org_find_window(0);
        army_org_get_selection_panel_bounds(&window_x, &window_y, &window_w, &window_h);
        army_org_close_window_by_id(2);
        army_org_transition_window_callback(window, army_org_draw_selection_summary, window_x, window_y, window_w, window_h);
        army_org_push_menu_state(0x11, 0, 0U);
        return;

    /* === Swap draft positions === */
    case 9:
        SQUAD_MENU->field_10A9 = 0;
        {
            SquadMenu *current;
            SquadMenu *next;
            current = SQUAD_MENU;
            current->field_10B9 = 1;
            next = SQUAD_MENU;
            current->field_10C4 = 0;
            next->field_10BC = 0x309;
            next->field_10C6 = 1;
            next->formation_slot = 4U;
        }
        army_org_set_direction_cursor(0, 0, 0);
        SQUAD_MENU->field_A2 = 1;
        army_org_show_member_comparison_panels();
        SQUAD_MENU->phase++;
        army_org_push_menu_state(0xA, 0, 0);
        return;

    case 10:
        if (D_800E8100 & 0x1000) {
            func_000c4a40(MENU + 0x610, 0xA);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            SQUAD_MENU->field_10B9 = 0;
            SQUAD_MENU->field_10C6 = 0;
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&window_x, &window_y, &window_w, &window_h);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, window_x, window_y, window_w, window_h);
            SQUAD_MENU->phase = 5;
            army_org_push_menu_state(0x11, 0, 0);
            return;
        }
        if (D_800E8100 & 0x8000) {
            /* Save an occupied source cell. Mask 0x80 gives result 8 for the empty ID. */
            slot_member = ARMY_ORG_WORKSPACE->squads[SQUAD_MENU->squad].members[SQUAD_MENU->formation_slot];
            SQUAD_MENU->member = (s16) slot_member;
            swap_result = army_org_check_member_selection(slot_member, 0x80U, 0U);
            if (swap_result != -1) {
                if (swap_result == 8) {
                    army_org_play_sound_effect(7);
                }
                return;
            }
            army_org_play_sound_effect(6);
            {
                SquadMenu *current;
                SquadMenu *next;
                current = SQUAD_MENU;
                current->field_9A = 1;
                next = SQUAD_MENU;
                current->swap_slot = current->formation_slot;
                next->phase++;
            }
            return;
        }
        army_org_move_formation_cursor(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        return;

    case 11:
        if (D_800E8100 & 0x1000) {
            func_000c4a40(MENU + 0x610, 0xA);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            SQUAD_MENU->field_9A = 0;
            SQUAD_MENU->phase--;
            return;
        }
        if (D_800E8100 & 0x8000) {
            /*
             * A swap keeps the same slot cost. The validator also checks room at
             * the saved cell for a displaced size 2 character.
             */
            if (!army_org_check_formation_action(&slot_message)) {
                /* Message zero rejects with sound only. Other failures use the 0x40000 group. */
                if (slot_message == 0) {
                    army_org_play_sound_effect(7);
                    return;
                }
                army_org_show_message(slot_message | 0x40000);
                return;
            }
            army_org_play_sound_effect(0);
            /* Move into a gap or exchange IDs. The helper moves the leader index with its occupant. */
            army_org_swap_squad_formation_slots(SQUAD_MENU->squad, SQUAD_MENU->swap_slot, SQUAD_MENU->formation_slot);
            SQUAD_MENU->field_9A = 0;
            SQUAD_MENU->phase--;
            return;
        }
        army_org_move_formation_cursor(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        return;

    case 12:
        /* Clear the committed draft before the shared release path can return any Soldiers. */
        SQUAD_MENU->field_A0 &= 0x7F;
        army_org_reset_squad_slots(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        SQUAD_MENU->phase = 99;
        /* fall through */
    case 99:
        {
            SquadMenu *menu = SQUAD_MENU;
            ArmyOrgSelectionCursor *cursor = &menu->lists[0];
            if (cursor->field_04 == 0) {
                cursor->field_04 = 2;
                cursor->page = 2;
                cursor->cursor = menu->saved_row;
                army_org_update_list_selection(0, 0, 2);
            } else if (cursor->field_04 == 1) {
                u16 row;
                if (((ArmyOrgWorkspace *)menu)->free_members >= 7) {
                    row = menu->saved_row + 6;
                } else {
                    row = menu->saved_row;
                }
                cursor->cursor = row;
                cursor->field_04 = 2;
                cursor->page = 2;
                army_org_update_list_selection(0, 0, 2);
            }
        }
        /* Release pending marks and return Soldiers only for members still present in row 30. */
        army_org_release_draft_squad_members();
        army_org_close_window_by_id(0x12);
        army_org_reset_menu_after_action();
        /* fall through */
    default:
        break;
    }
}

/* === Edit an existing squad === */
/* Return one for an occupied Soldier cell. The empty ID also exceeds the Soldier threshold. */
static inline s16 eligible_slot(u8 id)
{
    return (id >= ARMY_ORG_SOLDIER_MEMBER_START) & (id != ARMY_ORG_EMPTY_SLOT);
}

/*
 * Edit the selected player row directly and mirror it into row 30.
 * The secondary cursor can switch squads while the first picks members.
 * Leaving a squad commits its assignments and recomputes item capacity.
 * Returning from a pending cell choice preserves earlier edits.
 */
void army_org_update_squad_edit_menu(void)
{
    SquadMenu *message_menu;
    u8 *window;
    s16 bounds[4];
    u8 selection_message;
    u8 swap_message;
    SquadMenu *phase_owner;
    SquadMenu *transition_menu;
    s32 phase;
    s16 selected_member;
    s16 message_phase;
    s32 previous_squad_index;
    s32 soldier_limit;
    s32 legion_index;
    s32 swap_result;
    s32 member_squad_result;
    s32 message_code;
    s32 panel_mode;
    s32 member_error;
    s32 has_legion;
    s32 squad_legion;
    u8 phase_changed;
    s32 squad_result;
    s32 member_result;
    s32 slot_error;
    u16 saved_row;
    u16 replacement_squad;
    u16 squad_index;
    u16 previous_squad;
    u16 selected_squad;
    u16 page;
    u16 *list_page;
    u8 *panel;
    u8 slot_member;
    u8 shared_member;
    u8 swap_member;
    u8 candidate_member;
    ArmyOrgSquad *squad;
    ArmyOrgLegion *legion;

    phase = (s16)SQUAD_MENU->phase;
    list_page = &SQUAD_MENU->lists[0].page;
    switch (phase) {
    case 0:
        guTranslate(g_army_org_workspace + 0x1B0, 52.5f, -12.5f, 0.0f);
        army_org_reset_squad_slots(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        SQUAD_MENU->phase++;
        army_org_show_message(0x5000A);
        return;

    case 1:
        {
            SquadMenu *menu = SQUAD_MENU;
            SquadMenu *active;

            menu->lists[0].mode = 2U;
            active = SQUAD_MENU;
            menu->lists[0].active = 0xCU;
            active->field_130 = 0xC;
        }
        func_000BA2C0(0, 3);
        saved_row = SQUAD_MENU->saved_row;
        /* Round a positive odd saved row down to the preceding even row. */
        if ((s16)saved_row > 0 && (s16)saved_row % 2 == 1) {
            SQUAD_MENU->saved_row = saved_row - 1;
        }
        SQUAD_MENU->field_97 = 1;
        SQUAD_MENU->field_609 = 0;
        phase_owner = SQUAD_MENU;
        phase_owner->phase = 3;
        goto open_windows;

    case 2:
        {
            SquadMenu *menu = SQUAD_MENU;
            SquadMenu *active;

            menu->lists[0].mode = 2U;
            active = SQUAD_MENU;
            menu->lists[0].active = 0xCU;
            active->lists[1].active = 0;
            active->field_130 = 0xC;
        }
        func_000BA2C0(0, 3);
        SQUAD_MENU->field_609 = 0;
        phase_owner = SQUAD_MENU;
        phase_owner->phase++;
        /* fall through */
    case 3:
open_windows:
        if (army_org_find_window(0) == 0) {
            army_org_create_selection_panel();
        }
        if (army_org_find_window(0x12) == 0) {
            army_org_create_window(0x12U, 0xAU, army_org_draw_squad_formation_preview, 0x18, 0xA9, 0xB4, 0xE0);
        }
        SQUAD_MENU->phase++;
        army_org_push_menu_state(10, 0, 0);
        return;

    case 4:
        SQUAD_MENU->field_9A = 0;
        army_org_update_selection_list_flags(1U, 9, 0);
        SQUAD_MENU->phase++;
        return;

    case 5:
        if (D_800E8100 & 0x1000) {
            selected_squad = SQUAD_MENU->squad;
            if (selected_squad >= 0x80U) {
                army_org_play_sound_effect(7);
                return;
            }
            D_801939D5 = (u8) selected_squad;
            panel = g_army_org_workspace + 0x610;
            panel_mode = 2;
            func_000c4a40(panel, panel_mode);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_clear_squad_flags(0x80, 2);
            army_org_close_window_by_id(0x12);
            SQUAD_MENU->phase = 99;
            army_org_push_menu_state(10, 0, 0);
            return;
        }
        if (D_800E8100 & 0x8000) {
            /* Mask 9 tests IDs from 0x81 up and the squad lock. A missing leader also fails. */
            squad_result = army_org_check_squad_selection((u8)SQUAD_MENU->squad, 9U, 0U);
            if (squad_result != 1) {
                if (squad_result < 2) {
                    if (squad_result != -1) {
                        return;
                    }
                } else {
check_squad_error:
                    if (squad_result == 4) {
                        army_org_play_sound_effect(7);
                    }
                    return;
                }
                army_org_play_sound_effect(6);
                army_org_clear_squad_flags(0x80, 2);
                SQUAD_MENU->phase++;
                if (SQUAD_MENU->field_9E == 0) {
                    return;
                }
                SQUAD_MENU->field_9E = 0U;
                army_org_show_message(0x50001);
                return;
            }
            army_org_show_message(0x40053);
            return;
        }
        army_org_update_primary_selection(0U, 0U);
        return;

    case 6:
        {
            SquadMenu *menu = SQUAD_MENU;
            u16 active_row = menu->lists[0].active;
            u16 saved_cursor, saved_page;
            SquadMenu *active;
            /* Preserve the squad cursor in list 1 while list 0 switches to member operations. */
            menu->lists[1].mode = menu->lists[0].mode;
            active = SQUAD_MENU;
            menu->lists[1].active = active_row;
            saved_cursor = active->lists[0].cursor;
            saved_page = active->lists[0].page;
            active->lists[0].active = 210;
            active->lists[0].mode = 0;
            active->lists[1].cursor = saved_cursor;
            active->lists[1].field_04 = saved_page;
            active->lists[1].page = saved_page;
        }
        func_000BA2C0(0, 2);
        SQUAD_MENU->field_609 = 3;
        army_org_set_direction_cursor(0x1E, 0x8C, 1);
        SQUAD_MENU->field_97 = 1;
        SQUAD_MENU->saved_row = 0U;
        SQUAD_MENU->field_130 = 0xD2;
        SQUAD_MENU->phase++;
        return;

    case 7:
        SQUAD_MENU->field_10AC = 0x309;
        SQUAD_MENU->field_10C4 = 1;
        SQUAD_MENU->field_130 = 0xD2;
        SQUAD_MENU->lists[0].active = 0xD2U;
        if ((s16)SQUAD_MENU->saved_row < 0) {
            SQUAD_MENU->saved_row = 0U;
        }
        army_org_update_list_selection(0, 0U, 2U);
        army_org_reset_squad_slots(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        /* This project takes the source first in memcpy. Copy the selected row into row 30. */
        bcopy(&ARMY_ORG_WORKSPACE->squads[SQUAD_MENU->squad],
               &ARMY_ORG_WORKSPACE->squads[ARMY_ORG_PLAYER_SQUAD_LIMIT], sizeof(ArmyOrgSquad));
        army_org_update_selection_list_flags(0U, 0x100, 8);
        SQUAD_MENU->field_9A = 0;
        SQUAD_MENU->phase++;
        return;

    case 8:
        if (D_800E8100 & 0x1000) {
            selected_member = (s16)SQUAD_MENU->member;
            if (selected_member == ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(7);
                return;
            }
            panel = g_army_org_workspace + 0x610;
            if ((u16) *list_page < 2U) {
                army_org_play_sound_effect(7);
                return;
            }
            shared_member = selected_member;
            D_801939D4 = shared_member;
            panel_mode = 0;
            func_000c4a40(panel, panel_mode);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            /* Finalize the selected squad before returning to the squad list. */
            army_org_commit_squad((s32) SQUAD_MENU->squad);
            SQUAD_MENU->field_10A9 = 0;
            SQUAD_MENU->field_10C4 = 0;
            army_org_set_direction_cursor(0, 0, 0);
            army_org_clear_member_flags(0x80, 0);
            SQUAD_MENU->phase = 2;
            return;
        }
        if (D_800E8100 & 0x8000) {
            /* Only the swap precheck omits mask 0x01, which checks the squad lock. */
            member_squad_result = army_org_check_squad_selection((u8)SQUAD_MENU->squad, *list_page == 1 ? 8 : 9, 0U);
            switch (member_squad_result) {
            case -1:
                page = *list_page;
                if (page == 1) {
                    army_org_play_sound_effect(6);
                    SQUAD_MENU->field_9A = 0;
                    SQUAD_MENU->phase = 0xF;
                    return;
                }
                shared_member = (u8)SQUAD_MENU->member;
                /* Removal has no incoming member to check. Other additions reuse draft mode 8. */
                if (page != 0) {
                    member_result = army_org_check_member_selection(shared_member, 0x100U, 8U);
                } else {
                    member_result = -1;
                }
                switch (member_result) {
                case -1:
                    /* This gate starts at 0x80, one below the range test in army_org_check_squad_selection. */
                    if (SQUAD_MENU->squad >= 0x80U) {
                        army_org_show_message(0x40063);
                        return;
                    }
                    army_org_play_sound_effect(6);
                    if (SQUAD_MENU->field_182 == 2) {
                        ARMY_ORG_WORKSPACE->members[shared_member].flags = 1;
                    }
                    SQUAD_MENU->phase++;
                    return;
                case 9:
                    army_org_show_message(0x40073);
                    return;
                case 10:
                    army_org_play_sound_effect(7);
                    return;
                default:
                    return;
                }
            case 1:
                member_error = 0x56;
                if (SQUAD_MENU->field_182 == 2) {
                    member_error = 0x53;
                }
                army_org_show_message(member_error | 0x40000);
                return;
            case 4:
                army_org_show_message(0x40063);
                return;
            default:
                return;
            }
        }
        army_org_update_primary_selection(0U, 0U);
        if (army_org_read_menu_direction() >= 0) {
            return;
        }
        previous_squad = SQUAD_MENU->squad;
        army_org_update_list_selection(1, 0U, 1U);
        previous_squad_index = previous_squad & 0xFFFF;
        if (previous_squad_index == SQUAD_MENU->squad) {
            return;
        }
        /* Commit the previous squad before replacing the mirror with the new selection. */
        army_org_commit_squad(previous_squad_index);
        army_org_reset_squad_slots(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        bcopy(&ARMY_ORG_WORKSPACE->squads[SQUAD_MENU->squad],
               &ARMY_ORG_WORKSPACE->squads[ARMY_ORG_PLAYER_SQUAD_LIMIT], sizeof(ArmyOrgSquad));
        return;

    /* === Validate replacement or removal === */
    case 9:
        SQUAD_MENU->field_10A9 = 9;
        {
            SquadMenu *current = SQUAD_MENU;
            SquadMenu *next;
            current->field_9A = 1;
            next = SQUAD_MENU;
            current->field_10BC = 0x309;
            current->field_10C6 = 1;
            next->formation_slot = 4U;
            next->field_10BC = 0x309;
            next->field_10C6 = 1;
            if (next->field_182 == 0) {
                next->field_10A9 = 0;
                SQUAD_MENU->field_10C4 = 0;
                SQUAD_MENU->field_10B9 = 2;
                army_org_update_selection_list_flags(0U, 9, 0);
                army_org_set_direction_cursor(0, 0, 0);
            } else {
                next->field_130 = 0x12;
                next->field_10B9 = 0;
                army_org_set_direction_cursor(0x11A, 0xB4, 1);
            }
        }
        phase_owner = SQUAD_MENU;
        phase_owner->lists[0].active = 0x12U;
        phase_owner->field_A2 = 1;
        army_org_refresh_formation_menu_marker(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        army_org_show_member_comparison_panels();
        SQUAD_MENU->phase++;
        army_org_push_menu_state(10, 0, 0);
        return;

    case 10:
        if (D_800E8100 & 0x1000) {
            func_000c4a40(g_army_org_workspace + 0x610, 0xA);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, (s32) bounds[0], (s32) bounds[1], (s32) bounds[2], (s32) bounds[3]);
            /* Cancel the cell choice and clear bit 0x04. Phase 7 rebuilds the mirror. */
            army_org_clear_squad_member_flag_04(SQUAD_MENU->squad);
            SQUAD_MENU->field_10A9 = 0;
            SQUAD_MENU->field_10AC = 0x309;
            SQUAD_MENU->field_10C4 = 1;
            SQUAD_MENU->field_10C6 = 0;
            SQUAD_MENU->field_9A = 0;
            army_org_set_direction_cursor(0x20, 0x8C, 1);
            SQUAD_MENU->phase = 7;
            army_org_push_menu_state(17, 0, 0);
            return;
        }
        if (D_800E8100 & 0x8000) {
            selection_message = 0;
            squad_result = army_org_check_squad_selection((u8)SQUAD_MENU->squad, 9U, 0U);
            if (squad_result != 1) {
                if (squad_result >= 2) {
                    goto check_squad_error;
                }
                if (squad_result != -1) {
                    return;
                }
                /*
                 * Protected occupants cannot be displaced. Replacing a leader
                 * requires leadership and, for a character occupant, availability.
                 * The commander position specifically requires leadership 2.
                 */
                if (!army_org_check_formation_action(&selection_message)) {
                    if (selection_message != 0) {
                        army_org_show_message(selection_message | 0x40000);
                        return;
                    }
                    army_org_play_sound_effect(7);
                    return;
                }
                /* Messages 0x80 and 0x81 block losing a needed Soldier or appointing an ineligible commander. */
                if (selection_message & 0x80) {
                    switch (selection_message) {
                    case 0x80:
                        selection_message = 0x59;
                        break;
                    case 0x81:
                        selection_message = 0x75;
                        break;
                    }
                    army_org_show_message(selection_message | 0x40000);
                    return;
                }
                if (SQUAD_MENU->squad < 0x80U) {
                    SQUAD_MENU->phase++;
                    return;
                }
                army_org_show_message(0x40063);
                return;
            }
            slot_error = 0x56;
            if (SQUAD_MENU->field_182 != 0) {
                slot_error = 0x53;
            }
            army_org_show_message(slot_error | 0x40000);
            return;
        }
        army_org_move_formation_cursor(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        if (SQUAD_MENU->field_182 == 0) {
            return;
        }
        if (army_org_read_menu_direction() >= 0) {
            return;
        }
        army_org_update_primary_selection(0U, 1U);
        return;

    case 11:
        squad_index = SQUAD_MENU->squad;
        squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
        slot_member = squad->members[SQUAD_MENU->formation_slot];
        phase_changed = 0;
        /*
         * Removing the leader disbands the squad. Ask separately for the
         * squad in legion slot zero, since that removal disbands its legion
         * as well. A replacement takes the member checks instead.
         */
        if (((slot_member != ARMY_ORG_EMPTY_SLOT) & (squad->members[squad->leader] == slot_member)) &&
            SQUAD_MENU->field_182 == 0) {
            if (squad->flags & ARMY_ORG_FLAG_ASSIGNED) {
                u8 slot = army_org_find_squad_legion(squad_index & 0xFF);
                if (ARMY_ORG_WORKSPACE->legions[slot].squads[0] == SQUAD_MENU->squad) {
                    SQUAD_MENU->phase++;
                    army_org_show_message(0x4002B);
                    phase_changed = 1;
                }
            }
            if ((u8)phase_changed != 0) {
                return;
            }
            army_org_play_sound_effect(0);
            message_code = 0x4002C;
            message_menu = SQUAD_MENU;
            message_phase = message_menu->phase + 1;
            goto set_phase_and_message;
        }
        /* A reserve replacement can retain a Soldier cell, so it skips the loss check below. */
        if (SQUAD_MENU->field_182 != 0 && (s16)SQUAD_MENU->member == 0) {
            army_org_play_sound_effect(0);
            SQUAD_MENU->phase = 13;
            return;
        }
        candidate_member = squad->members[SQUAD_MENU->formation_slot];
        if (eligible_slot(candidate_member) &&
            (army_org_is_legion_commander_squad((u8)SQUAD_MENU->squad) & 0xFF)) {
            /*
             * Each Soldier cell in the commander squad supports one other
             * squad, regardless of the Soldier count in the cell. Subtract the
             * commander from occupied legion slots. Equality means the legion
             * needs every such cell, so losing this one returns to phase 10.
             */
            soldier_limit = (army_org_count_legion_squads(army_org_find_squad_legion((s32) (u8)SQUAD_MENU->squad) & 0xFF) & 0xFF) - 1;
            if (soldier_limit == (army_org_count_squad_soldier_slots(SQUAD_MENU->squad) & 0xFF)) {
                message_menu = SQUAD_MENU;
                message_code = 0x40059;
                message_phase = 0xA;
set_phase_and_message:
                message_menu->phase = message_phase;
                army_org_show_message(message_code);
                return;
            }
        }
        army_org_play_sound_effect(0);
        SQUAD_MENU->phase = 13;
        return;

    case 12:
        /* Zero accepts the leader removal. Other responses return to cell selection. */
        if (SQUAD_MENU->field_9B == 0) {
            SQUAD_MENU->field_A0 |= 0x80;
            transition_menu = SQUAD_MENU;
            transition_menu->phase = 13;
            return;
        }
        SQUAD_MENU->phase = 0xA;
        army_org_push_menu_state(0xA, 0, 0U);
        return;

    /* === Apply the edit and refresh dependent rows === */
    case 13:
        replacement_squad = SQUAD_MENU->squad;
        squad_legion = 0;
        {
            u8 *workspace = g_army_org_workspace;
            shared_member = (u8) ((SquadMenu *)workspace)->member;
            has_legion = 0;
            /* Capture the old link before removal can detach the squad or disband the legion. */
            if (((ArmyOrgWorkspace *)workspace)->squads[replacement_squad].flags & ARMY_ORG_FLAG_ASSIGNED) {
                has_legion = 1;
                squad_legion = army_org_find_squad_legion(replacement_squad & 0xFF) & 0xFF;
            }
        }
        /*
         * For a surviving squad, the helper refreshes movement, draw masks and
         * item_count. That byte holds the sum of class capacities, using class
         * pair (1, 1) for Soldiers and ID zero. The item pass copies nonzero
         * IDs forward, then releases and clears entries from capacity through
         * slot 9. The sum itself has no explicit clamp to ten.
         */
        army_org_apply_squad_member_edit(SQUAD_MENU->squad, SQUAD_MENU->formation_slot, shared_member & 0xFF);
        bcopy(&ARMY_ORG_WORKSPACE->squads[SQUAD_MENU->squad],
               &ARMY_ORG_WORKSPACE->squads[ARMY_ORG_PLAYER_SQUAD_LIMIT], sizeof(ArmyOrgSquad));
        if (has_legion & 0xFF) {
            legion_index = squad_legion & 0xFFFF;
            legion = &ARMY_ORG_WORKSPACE->legions[legion_index];
            /* Refresh movement and set field_0B to 11 minus the occupied squad count. */
            legion->field_0A = func_000bd26c(legion_index);
            legion->field_0B = army_org_calc_legion_field_0b(legion_index);
        }
        if (army_org_count_occupied_formation_slots(SQUAD_MENU->squad) == 0) {
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary, (s32) bounds[0], (s32) bounds[1], (s32) bounds[2], (s32) bounds[3]);
            SQUAD_MENU->field_9A = 0;
            army_org_clear_squad_member_flag_04(SQUAD_MENU->squad);
            /* The repeated store preserves KMC scheduling. */
            SQUAD_MENU->field_10A9 = 0;
            SQUAD_MENU->field_10A9 = 0;
            {
                SquadMenu *current = SQUAD_MENU;
                SquadMenu *next;
                current->field_9A = 0;
                next = SQUAD_MENU;
                current->field_10C4 = 0;
                current->field_10C6 = 0;
                next->field_97 = 1;
            }
            army_org_set_direction_cursor(0, 0, 0);
            army_org_clear_member_flags(0x80, 0);
            /* An empty squad can change both order tables and both lists. */
            army_org_compact_squad_order();
            army_org_compact_legion_order();
            army_org_build_legion_list();
            army_org_build_independent_squad_list();
            SQUAD_MENU->field_A0 &= 0x7F;
            SQUAD_MENU->phase = 2;
            return;
        }
        /* After removal, stay on the grid. Replacement goes through phase 14 to the member list. */
        if (SQUAD_MENU->field_182 == 0) {
            SQUAD_MENU->phase = 0xA;
            return;
        }
        SQUAD_MENU->field_9A = 0;
        SQUAD_MENU->phase++;
        return;

    case 14:
        window = army_org_find_window(0);
        army_org_get_selection_panel_bounds(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
        army_org_close_window_by_id(2);
        army_org_transition_window_callback(window, army_org_draw_selection_summary, (s32) bounds[0], (s32) bounds[1], (s32) bounds[2], (s32) bounds[3]);
        SQUAD_MENU->field_10A9 = 0;
        SQUAD_MENU->field_10C6 = 0;
        army_org_set_direction_cursor(0x1E, 0x8C, 1);
        SQUAD_MENU->field_A0 &= 0x7F;
        SQUAD_MENU->phase = 7;
        army_org_push_menu_state(17, 0, 0);
        return;

    /* === Rearrange an existing squad === */
    case 15:
        SQUAD_MENU->field_10A9 = 0;
        {
            SquadMenu *current = SQUAD_MENU;
            SquadMenu *next;
            current->field_10B9 = 1;
            next = SQUAD_MENU;
            current->field_10C4 = 0;
            next->field_10BC = 0x309;
            next->field_10C6 = 1;
            next->formation_slot = 4U;
        }
        army_org_set_direction_cursor(0, 0, 0);
        SQUAD_MENU->field_A2 = 1;
        army_org_show_member_comparison_panels();
        SQUAD_MENU->phase++;
        army_org_push_menu_state(10, 0, 0);
        return;

    case 16:
        if (D_800E8100 & 0x1000) {
            func_000c4a40(g_army_org_workspace + 0x610, 0xA);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            SQUAD_MENU->phase = 0xE;
            return;
        }
        if (D_800E8100 & 0x8000) {
            /* Read the source from the selected squad. Save its cell separately from its member ID. */
            swap_member = ARMY_ORG_WORKSPACE->squads[SQUAD_MENU->squad].members[SQUAD_MENU->formation_slot];
            SQUAD_MENU->member = (s16) swap_member;
            swap_result = army_org_check_member_selection(swap_member, 0x80U, 0U);
            if (swap_result != -1) {
                if (swap_result == 8) {
                    army_org_play_sound_effect(7);
                }
                return;
            }
            army_org_play_sound_effect(6);
            {
                SquadMenu *current = SQUAD_MENU;
                SquadMenu *next;
                u16 slot;
                current->field_9A = 1;
                slot = current->formation_slot;
                next = SQUAD_MENU;
                current->swap_slot = slot;
                next->phase++;
            }
            return;
        }
        army_org_move_formation_cursor(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        return;

    case 17:
        if (D_800E8100 & 0x1000) {
            func_000c4a40(g_army_org_workspace + 0x610, 0xA);
            army_org_push_menu_state(0xD, 1, 0U);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            SQUAD_MENU->field_9A = 0;
            SQUAD_MENU->phase--;
            return;
        }
        if (D_800E8100 & 0x8000) {
            /* Only a confirmed, valid destination reaches the write. Back returns to source selection. */
            if (!army_org_check_formation_action(&swap_message)) {
                if (swap_message == 0) {
                    army_org_play_sound_effect(7);
                    return;
                }
                army_org_show_message(swap_message | 0x40000);
                return;
            }
            army_org_play_sound_effect(0);
            /* Swap in the player row first, then copy the result to the preview. */
            army_org_swap_squad_formation_slots((s32) SQUAD_MENU->squad, (s32) SQUAD_MENU->swap_slot, (s32) SQUAD_MENU->formation_slot);
            bcopy(&ARMY_ORG_WORKSPACE->squads[SQUAD_MENU->squad],
                   &ARMY_ORG_WORKSPACE->squads[ARMY_ORG_PLAYER_SQUAD_LIMIT], sizeof(ArmyOrgSquad));
            SQUAD_MENU->field_9A = 0;
            SQUAD_MENU->phase--;
            return;
        }
        army_org_move_formation_cursor(ARMY_ORG_PLAYER_SQUAD_LIMIT);
        return;

    case 99:
        /* Commit a populated selection, including any change to commander Soldier capacity. */
        if (army_org_count_occupied_formation_slots(SQUAD_MENU->squad) != 0) {
            army_org_commit_squad((s32) SQUAD_MENU->squad);
        }
        army_org_reset_menu_after_action();
        return;
    }
}

/* === Removal cursor callback === */
/*
 * Set the removal cursor fields at +0x10B9, +0x10BC and +0x10C6.
 * The caller handles selection and membership changes.
 */
void army_org_init_member_removal_cursor(void)
{
    SQUAD_MENU->field_10B9 = 2;
    SQUAD_MENU->field_10BC = 0x309;
    SQUAD_MENU->field_10C6 = 1;
}
