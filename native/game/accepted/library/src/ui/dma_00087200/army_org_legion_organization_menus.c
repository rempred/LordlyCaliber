/*
 * Army organization menus for creating legions, assigning or releasing
 * squads, choosing a formation and moving squads between slots.
 * LegionMenuView reads the phase at +0x122, squad and legion indices at
 * +0x18C and +0x18E, and current and saved slots at +0x198 and +0x19E.
 * ArmyOrgLegion rows start at +0x10D4. Each stores five squad IDs at
 * row offset 2, a formation at 7, occupied count at 8 and capacity at 9.
 *
 * Creation stops at six legions. Row searches cover indices 0 through 9,
 * row 10 is the draft or preview, and the workspace contains twelve rows.
 * To raise the playable limit, also check used[6] in func_000da69c, the
 * six legion_indices in ArmyOrgSelection and the packed source scan in
 * func_000c1d68. For slot changes, coordinate both assignment paths with
 * swap validation, cursor navigation and army_org_detach_legion_squad.
 */
#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_window_calls.h"
#include "game/character_record.h"
#include "game/menu_cursor_stack.h"

struct ListMenu;

typedef struct {
    u8 reserved_00[0x50];
    s32 position;
    s32 count;
    s32 field_58;
} ArmyOrgMenuPage;

typedef struct {
    u8 pad_000[0x122];
    s16 phase;
    u8 pad_124[0xC];
    u16 field_130;
    u8 pad_132[0x2];
    u16 field_134;
    u16 field_136;
    u16 field_138;
    u16 field_13A;
    u16 field_13C;
    u16 field_13E;
    u16 field_140;
    u16 field_142;
    s32 field_144;
    u8 pad_148[0x8];
    u16 field_150;
    u8 pad_152[0x2];
    u16 field_154;
    u16 field_156;
    u16 field_158;
    u16 field_15A;
    u8 pad_15C[0x26];
    u16 field_182;
    u16 field_184;
    u8 pad_186[0x6];
    u16 squad_index;
    u16 legion_index;
    u8 pad_190[0x8];
    u16 slot;
    u16 field_19A;
    u8 pad_19C[0x2];
    u16 saved_slot;
    u8 pad_1A0[0x2];
    u16 field_1A2;
    u8 pad_1A4[0x1914];
    ArmyOrgMenuPage pages[3];
    u16 field_1BCC;
    u8 pad_1BCE[0x2];
    s32 page_index;
} LegionMenuView;

static const u8 s_legion_menu_padding[8] = { 0 };

extern u8 D_801939D4;
extern u8 D_801939D5;
extern u8 D_801939D6;

void army_org_show_message(s32 message);
u16 army_org_count_available_legion_commanders(void);
void army_org_create_selection_panel(void);
u16 army_org_count_legion_commander_candidates(void);
void army_org_clear_squad_flags(s32 clear, s32 set);
int army_org_is_character_available(void *record);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_update_default_selection(void);
void func_000c4a40(void *object, s32 request);
s32 army_org_squad_leader_has_legion_leadership(u8 squad);
u8 army_org_squad_has_protected_leader(u8 legion);
u16 army_org_count_legion_squad_candidates(void);
void army_org_move_legion_slot_cursor(u16 legion);
s32 army_org_read_menu_direction(void);
void army_org_update_primary_selection(u8 first, u8 second);
void army_org_trim_legion_to_commander_capacity(u8 *legion);
u16 army_org_build_independent_squad_list(void);
void army_org_build_legion_list(void);
void army_org_clear_draft_legion_squad_marks(void);
void army_org_reset_menu_after_action(void);
void func_000BA2C0(s32 type, s32 mode);
u16 army_org_count_unlocked_legions(void);
void army_org_refresh_selection_panel(void);
void army_org_disband_legion(u16 legion);
void army_org_detach_legion_squad(u16 legion, u16 slot);
u8 *army_org_find_window(s32 id);
void army_org_normalize_list_cursor(struct ListMenu *menu);
s32 func_000bd26c(s32 legion);
s32 army_org_calc_legion_field_0b(s32 legion);
void army_org_compact_squad_order(void);
void army_org_compact_legion_order(void);
void army_org_load_menu_page(s32 index, s32 rows, u8 both);
void army_org_save_selection_and_load_menu_page(s32 index, s32 mode);
void func_000A0DAC(s32 unused, s32 window_address, u8 layer);
void army_org_draw_legion_slot_summary(s32 unused, s32 window_address, u8 page);
void army_org_draw_selection_summary(s32 unused, s32 window_address, u8 page);
s32 army_org_find_member_squad(s32 member);
void army_org_transition_window_callback(u8 *window, ArmyOrgWindowCallback pending, s32 left, s32 top, s32 right, s32 bottom);
void army_org_get_selection_panel_bounds(s16 *x, s16 *y, s16 *w, s16 *h);
void army_org_close_window_by_id(s32 id);
void army_org_mark_squad_members_in_legion(u8 squad);

static void army_org_commit_legion(u16 legion);
static u8 func_000da66c(void);
static u8 func_000da69c(void);
static void func_000da730(void);
static void func_000da77c(void);
static void army_org_assign_squad_to_legion_slot(u16 g, u16 sq, u16 slot);
static void func_000da964(u16 legion);
static void func_000daa84(u8 sq, u8 k);

#define WORK g_army_org_workspace
#define MENU(base) ((LegionMenuView *)(base))
#define PHASE(base) (MENU(base)->phase)
#define SQUAD_ID(base) (MENU(base)->squad_index)
#define SLOT(base) (MENU(base)->slot)
#define LEGION_ID(base) MENU(base)->legion_index
#define SQUAD(base) (((ArmyOrgWorkspace *)(base))->squads[SQUAD_ID(base)])
#define LEGION(base) (((ArmyOrgWorkspace *)(base))->legions[LEGION_ID(base)])
#define PREVIEW_LEGION(base) (((ArmyOrgWorkspace *)(base))->legions[ARMY_ORG_ACTIVE_LEGION_LIMIT])
#define WORD(base, off) (*(s32 *)((base) + (off)))
#define PAGE_INDEX(base) (MENU(base)->page_index)
#define PAGE(base) (MENU(base)->pages[PAGE_INDEX(base)])
#define SH(base, offset) (*(s16 *)((base) + (offset)))
#define SQUAD_SLOT(base, index) (((base) + (index))[ARMY_ORG_OFFSETOF(ArmyOrgLegion, squads)])
#define SAVED_SLOT(base) MENU(base)->saved_slot

/* === Create a legion === */
/* Open squad details for the selection in menu. IDs from 0x80 up give only an error sound. */
static inline void inspect_squad(u8 *menu)
{
    if (SQUAD_ID(menu) >= 0x80) {
        army_org_play_sound_effect(7);
    } else {
        D_801939D5 = SQUAD_ID(menu);
        func_000c4a40(menu + 0x610, 2);
        army_org_push_menu_state(13, 1, 0);
    }
}

/*
 * Build the new legion in row 10. The first squad commands from slot 0.
 * Before that choice, back exits. Afterwards, back on the squad list
 * finishes the draft, while back at a slot drops only that placement.
 * Phase 98 allocates the actual row and publishes the commander member ID.
 */
void army_org_update_legion_creation_menu(void)
{
    u8 *menu, *confirm;
    u8 allowed;
    u16 buttons, index;
    ArmyOrgSquad *squad;
    ArmyOrgLegion *legion;

    switch (PHASE(WORK)) {
    case 0:
        func_000da730();
        /* Check the six legion ceiling before searching for a commander. */
        if (ARMY_ORG_WORKSPACE->legion_count >= 6) {
            PHASE(WORK) = 99;
            army_org_show_message(0x40006);
        /* The initial scan needs an unassigned, unlocked squad with an available leader rated 2. */
        } else if (!army_org_count_available_legion_commanders()) {
            PHASE(WORK) = 99;
            army_org_show_message(0x40010);
        } else {
            PHASE(WORK)++;
            army_org_show_message(0x50005);
        }
        break;
    case 1:
        func_000da730();
        {
            u8 *cursor, *input, *phase_menu;
            u8 *menu, *current;

            menu = WORK;
            menu[0x609] = 3;
            cursor = WORK;
            MENU(menu)->field_136 = 36;
            MENU(menu)->field_150 = 0;
            MENU(menu)->field_142 = 0;
            MENU(menu)->field_13A = 0;
            MENU(menu)->field_13C = 0;
            MENU(menu)->field_138 = 3;
            MENU(menu)->field_134 = 3;
            MENU(menu)->field_13E = 3;
            cursor[0x14D] = 0;
            current = WORK;
            current[0x9A] = 0;
            input = WORK;
            MENU(current)->field_130 = 36;
            SQUAD_ID(current) = 0;
            MENU(current)->field_184 = 0;
            MENU(current)->field_182 = 3;
            input[0x97] = 1;
            phase_menu = WORK;
            MENU(input)->field_19A = 0xFE;
            PHASE(phase_menu)++;
        }
        /* fall through */
    case 2:
        WORK[0x14D] = 2;
        army_org_create_selection_panel();
        PHASE(WORK)++;
        /* fall through */
    case 3:
        /* Mark locked squads, leaders without leadership 2 and unavailable leaders with 0x80. */
        army_org_count_legion_commander_candidates();
        army_org_update_list_selection(0, 0, 2);
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        /* fall through */
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            confirm = WORK;
            inspect_squad(confirm);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_clear_squad_flags(0x80, 2);
            MENU(WORK)->field_130 = 4;
            func_000da730();
            PHASE(WORK) = 99;
        } else if (buttons & 0x8000) {
            ArmyOrgSquad *squad;
            u8 leader;

            squad = &ARMY_ORG_WORKSPACE->squads[SQUAD_ID(WORK)];
            leader = squad->members[squad->leader];
            /* For a marked entry, distinguish a lock from a leadership or availability failure. */
            if (squad->flags & 0x80) {
                if (squad->flags & ARMY_ORG_FLAG_LOCKED) {
                    army_org_show_message(0x4005F);
                } else if ((u8)army_org_is_character_available(&g_player_character_records[leader])) {
                    army_org_show_message(0x4004B);
                } else {
                    army_org_show_message(0x4007A);
                }
            } else {
                army_org_play_sound_effect(6);
                /* Stage the commander first. Subsequent slot selection starts at position 1. */
                army_org_assign_squad_to_legion_slot(10, SQUAD_ID(WORK), 0);
                army_org_clear_squad_flags(0x80, 2);
                army_org_update_selection_list_flags(1, 17, 1);
                SLOT(WORK) = 1;
                PHASE(WORK)++;
                army_org_show_message(0x50006);
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 5:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            confirm = WORK;
            inspect_squad(confirm);
        } else if (buttons & 0x8000) {
            /*
             * Mask 25 is 0x19. Check the squad index, leader and lock, then
             * mode 1 checks pending bit 0x02 and leader availability. A return
             * of negative one allows slot selection.
             */
            switch (army_org_check_squad_selection(SQUAD_ID(WORK), 25, 1)) {
            case -1:
                army_org_play_sound_effect(6);
                WORK[0x14D] = 0;
                army_org_set_direction_cursor(282, 180, 1);
                WORK[0x9A] = 1;
                PHASE(WORK)++;
                break;
            case 1:
                army_org_show_message(0x4005F);
                break;
            case 5:
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 6:
                army_org_show_message(0x4007A);
                break;
            }
        /* With the commander already placed, this input requests commit. */
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(WORK) = 98;
        } else {
            army_org_update_default_selection();
        }
        break;
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            confirm = WORK;
            inspect_squad(confirm);
        } else if (buttons & 0x8000) {
            allowed = 0;
            /* The highlighted squad can change during navigation, so repeat the list checks. */
            switch (army_org_check_squad_selection(SQUAD_ID(WORK), 25, 1)) {
            case -1:
                menu = WORK;
                legion = &((ArmyOrgWorkspace *)menu)->legions[10];
                /*
                 * Replacing slot zero requires a qualified incoming commander.
                 * Here the protection test applies to the outgoing leader. The
                 * nonzero slot branch tests the incoming leader instead.
                 */
                if (!SLOT(menu)) {
                    if (!(u8)army_org_squad_leader_has_legion_leadership(SQUAD_ID(menu))) {
                        army_org_show_message(0x4003A);
                        break;
                    }
                    /* Protected primary IDs for members 1 through 99 are 0x51, 0x52, 0x53 and 0xA3. */
                    if (army_org_squad_has_protected_leader(legion->squads[0])) {
                        army_org_show_message(0x40049);
                        break;
                    }
                    /*
                     * Count the commander once plus one per occupied Soldier cell
                     * in its nine positions. Two such cells support three squads in
                     * all. Ask before making a change that would drop any squads.
                     */
                    if (army_org_count_squad_soldier_slots(SQUAD_ID(WORK)) + 1 < legion->count) {
                        PHASE(WORK)++;
                        army_org_show_message(0x6001B);
                        break;
                    }
                    allowed++;
                } else {
                    if (army_org_squad_has_protected_leader(SQUAD_ID(menu))) {
                        army_org_show_message(0x40049);
                        break;
                    }
                    /* At capacity, replacing an occupied slot is still possible. */
                    if (legion->squads[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT && legion->capacity <= legion->count) {
                        army_org_show_message(0x40007);
                        break;
                    }
                    /*
                     * squads starts two bytes into the row. Raw offsets 3 and 4
                     * therefore read squad slots 1 and 2, the required supports.
                     */
                    if (SLOT(WORK) >= 3 && ((u8 *)legion)[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT) {
                        army_org_show_message(0x40008);
                        break;
                    }
                    allowed++;
                }
                break;
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 1:
                army_org_show_message(0x4005F);
                break;
            case 5:
                army_org_show_message(0x40065);
                break;
            case 6:
                army_org_show_message(0x4007A);
                break;
            }
            if (allowed) {
                army_org_play_sound_effect(0);
                army_org_assign_squad_to_legion_slot(10, SQUAD_ID(WORK), SLOT(WORK));
                WORK[0x9A] = 0;
                WORK[0x14D] = 2;
                army_org_set_direction_cursor(0, 0, 0);
                /* With no remaining candidate, finish without another trip through the list. */
                if (!army_org_count_legion_squad_candidates()) {
                    PHASE(WORK) = 98;
                } else {
                    PHASE(WORK)--;
                }
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_set_direction_cursor(0, 0, 0);
            WORK[0x9A] = 0;
            WORK[0x14D] = 2;
            PHASE(WORK)--;
        } else {
            army_org_move_legion_slot_cursor(10);
            if (army_org_read_menu_direction() < 0) {
                army_org_update_primary_selection(0, 1);
            }
        }
        break;
    case 7:
        confirm = WORK;
        legion = &((ArmyOrgWorkspace *)confirm)->legions[10];
        /*
         * A zero response accepts the smaller capacity. Trimming visits
         * occupied slots from 4 down to 1 until the count fits, skipping gaps.
         */
        if (!confirm[0x9B]) {
            army_org_assign_squad_to_legion_slot(10, SQUAD_ID(confirm), SLOT(confirm));
            army_org_trim_legion_to_commander_capacity((u8 *)legion);
            WORK[0x14D] = 2;
            PHASE(WORK) = 5;
            WORK[0x9A] = 0;
        } else {
            PHASE(confirm)--;
        }
        break;
    case 98:
        /* Commit before resetting the preview so all five slot IDs reach the player row. */
        index = func_000da66c();
        army_org_commit_legion(index);
        army_org_build_independent_squad_list();
        army_org_build_legion_list();
        MENU(WORK)->field_130 = 4;
        func_000da730();
        army_org_clear_squad_flags(0x80, 0);
        PHASE(WORK)++;
        {
            /* Index the newly committed row and follow slot zero to the leader for the message. */
            u8 selected_squad = ((ArmyOrgWorkspace *)(index * sizeof(ArmyOrgLegion) + (u32)WORK))->legions[0].squads[0];
            squad = &ARMY_ORG_WORKSPACE->squads[selected_squad];
        }
        D_801939D4 = squad->members[squad->leader];
        army_org_show_message(0x5001C);
        break;
    case 99:
        /* Clear pending bit 0x02 on squads still in the draft, then clear leftover links to row 10. */
        army_org_clear_draft_legion_squad_marks();
        func_000da77c();
        army_org_reset_menu_after_action();
        break;
    }
}

/* === Add or replace squads === */
/* Copy the selected row in menu to preview row 10. This project passes the source first. */
static inline void copy_legion(u8 *menu)
{
    bcopy(&LEGION(menu), &PREVIEW_LEGION(menu), sizeof(ArmyOrgLegion));
}

/* Restore list input and step back one phase from the destination cursor. */
static inline void resume_squad_list(void)
{
    army_org_set_direction_cursor(32, 180, 1);
    WORK[0x9A] = 0;
    WORK[0x14D] = 2;
    PHASE(WORK)--;
}

/*
 * Assign an independent squad to an existing legion. Accepted changes
 * write the selected row immediately and refresh row 10. Leaving the
 * squad list or switching legions finalizes assignment flags and counts
 * for the row being left. A pending slot choice can still be cancelled.
 */
void army_org_update_legion_assignment_menu(void)
{
    u8 *menu;
    u16 buttons, saved_legion;
    ArmyOrgSquad *squad;
    ArmyOrgLegion *legion;
    u8 allowed;

    switch (PHASE(WORK)) {
    case 0:
        func_000da730();
        /* Both a destination and a supply of independent squads are required. */
        if (!ARMY_ORG_WORKSPACE->legion_count) {
            PHASE(WORK) = 99;
            army_org_show_message(0x4000A);
        } else if (!ARMY_ORG_WORKSPACE->independent_squads) {
            PHASE(WORK) = 99;
            army_org_show_message(0x4004C);
        } else {
            PHASE(WORK)++;
            army_org_show_message(0x50012);
        }
        break;
    case 1: {
        u8 *view, *flags;

        MENU(WORK)->field_136 = 8;
        MENU(WORK)->field_156 = 0;
        func_000BA2C0(0, 4);
        WORK[0x14D] = 0;
        view = WORK;
        view[0x609] = 3;
        flags = WORK;
        MENU(view)->field_130 = 8;
        flags[0x9C] = 1;
        PHASE(WORK)++;
        break;
    }
    case 2:
        WORK[0x14D] = 0;
        army_org_create_selection_panel();
        PHASE(WORK)++;
        /* fall through */
    case 3:
        /* Mark locked nonempty legions with 0x80 among the first six rows. */
        army_org_count_unlocked_legions();
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            u8 *view = WORK;
            D_801939D6 = LEGION_ID(view);
            func_000c4a40(view + 0x610, 4);
            army_org_push_menu_state(13, 1, 0);
        } else if (buttons & 0x8000) {
            /* Entry uses the 0x80 list mark. The squad picker checks the legion lock directly. */
            if (!(LEGION(WORK).flags & 0x80)) {
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                army_org_show_message(0x50006);
            } else {
                army_org_show_message(0x4005B);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_reset_menu_after_action();
        } else {
            army_org_update_default_selection();
        }
        break;
    case 5: {
        u8 *footer;
        u8 *saved, *list, *display, *input;
        u16 previous_top;
        u8 prior_mode;

        saved = WORK;
        /* Preserve the legion cursor in the second list before opening the squad list. */
        saved[0x16D] = saved[0x14D];
        list = WORK;
        MENU(saved)->field_156 = MENU(saved)->field_136;
        MENU(list)->field_15A = MENU(saved)->field_13A;
        MENU(list)->field_154 = MENU(list)->field_158 = MENU(saved)->field_134;
        /* Start the preview from the full selected record, including count and capacity. */
        bcopy(&LEGION(list), &PREVIEW_LEGION(list), sizeof(ArmyOrgLegion));
        MENU(WORK)->field_136 = 36;
        func_000BA2C0(0, 3);
        display = WORK;
        previous_top = MENU(saved)->field_13A;
        display[0x609] = 3;
        input = WORK;
        MENU(display)->field_184 = previous_top;
        MENU(display)->field_130 = 36;
        MENU(saved)->field_13E = MENU(input)->field_154;
        prior_mode = input[0x16D];
        saved[0x14D] = 2;
        footer = WORK;
        MENU(saved)->field_140 = prior_mode;
        MENU(saved)->field_13C = MENU(footer)->field_15A;
        MENU(footer)->field_19A = 0xFE;
        SLOT(footer) = 0;
        footer[0x97] = 1;
        army_org_set_direction_cursor(32, 180, 1);
        army_org_refresh_selection_panel();
        PHASE(WORK)++;
    }
        /* fall through */
    case 6:
        army_org_count_legion_squad_candidates();
        PHASE(WORK)++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 7:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_squad(WORK);
        } else if (buttons & 0x8000) {
            /* Check both locks, pending bit 0x02, protection and leader availability. */
            if (LEGION(WORK).flags & 0x10) {
                army_org_show_message(0x4005B);
            } else if (SQUAD(WORK).flags & 2) {
                army_org_play_sound_effect(7);
            } else if (army_org_squad_has_protected_leader(SQUAD_ID(WORK))) {
                army_org_show_message(0x40049);
            } else {
                u8 *view = WORK;
                u16 squad_id = SQUAD_ID(view);
                s32 offset = squad_id * sizeof(ArmyOrgSquad);
                ArmyOrgSquad *selected;

                if (((ArmyOrgWorkspace *)(view + offset))->squads[0].flags & 0x10) {
                    army_org_show_message(0x4005F);
                } else {
                    selected = &((ArmyOrgWorkspace *)view)->squads[squad_id];
                    if (!(u8)army_org_is_character_available(&g_player_character_records[selected->members[selected->leader]])) {
                        army_org_show_message(0x4007A);
                    } else {
                        army_org_play_sound_effect(6);
                        army_org_set_direction_cursor(282, 180, 1);
                        WORK[0x14D] = 0;
                        WORK[0x9A] = 1;
                        PHASE(WORK)++;
                    }
                }
            }
        } else if (buttons & 0x4000) {
            u8 *view, *cursor;
            u8 previous_mode;
            u16 previous_position;
            u16 previous_top;
            u16 restored_top;

            /* Back copies the latest preview into the selected row and finalizes it before closing. */
            bcopy(&PREVIEW_LEGION(WORK), &LEGION(WORK), sizeof(ArmyOrgLegion));
            func_000da964(LEGION_ID(WORK));
            army_org_clear_squad_flags(0x80, 0);
            func_000da730();
            army_org_play_sound_effect(1);
            view = WORK;
            previous_mode = view[0x14D];
            previous_position = MENU(view)->field_134;
            previous_top = MENU(view)->field_13A;
            view[0x609] = 3;
            view[0x14D] = 0;
            cursor = WORK;
            MENU(view)->field_136 = 8;
            MENU(view)->field_130 = 8;
            MENU(view)->field_13E = previous_position;
            MENU(view)->field_140 = previous_mode;
            MENU(view)->field_13C = previous_top;
            MENU(cursor)->field_138 = 4;
            MENU(cursor)->field_134 = 4;
            MENU(cursor)->field_182 = 4;
            MENU(cursor)->field_1A2 = MENU(cursor)->field_19A;
            MENU(cursor)->field_13A = MENU(cursor)->field_15A;
            restored_top = MENU(view)->field_13A;
            MENU(cursor)->field_156 = 0;
            cursor[0x97] = 0;
            MENU(cursor)->field_184 = restored_top;
            army_org_set_direction_cursor(0, 0, 0);
            army_org_refresh_selection_panel();
            if (!ARMY_ORG_WORKSPACE->independent_squads) {
                PHASE(WORK) = 99;
            } else {
                PHASE(WORK) = 3;
            }
        } else {
            army_org_update_primary_selection(0, 0);
            if (army_org_read_menu_direction() < 0) {
                saved_legion = LEGION_ID(WORK);
                army_org_update_list_selection(1, 0, 1);
                if (saved_legion != LEGION_ID(WORK)) {
                    /* Copy the new selection, then finalize the old legion by its saved index. */
                    copy_legion(WORK);
                    func_000da964(saved_legion);
                    army_org_clear_squad_flags(0x80, 0);
                    army_org_count_unlocked_legions();
                    army_org_count_legion_squad_candidates();
                }
            }
        }
        break;
    case 8:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            inspect_squad(WORK);
        } else if (buttons & 0x8000) {
            menu = WORK;
            legion = &PREVIEW_LEGION(menu);
            squad = &SQUAD(menu);
            allowed = 0;
            /*
             * Recheck the incoming squad even for slot zero. The later commander
             * branch also checks protection on the leader being displaced.
             */
            if (SQUAD(menu).flags & 2) {
                army_org_show_message(0x40065);
            } else if (army_org_squad_has_protected_leader(SQUAD_ID(menu))) {
                army_org_show_message(0x40049);
            } else if (SQUAD(WORK).flags & 0x10) {
                army_org_show_message(0x4005F);
            } else if (!(u8)army_org_is_character_available(&g_player_character_records[squad->members[squad->leader]])) {
                army_org_show_message(0x4007A);
            /* Only an empty noncommand slot needs extra capacity. Slots 3 and 4 still need 1 and 2. */
            } else if (SLOT(WORK) && legion->squads[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT && legion->capacity <= legion->count) {
                army_org_show_message(0x40007);
            } else if (SLOT(WORK) >= 3 && ((u8 *)legion)[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT) {
                army_org_show_message(0x40008);
            } else if (!SLOT(WORK)) {
                if (!(u8)army_org_squad_leader_has_legion_leadership(SQUAD_ID(WORK))) {
                    army_org_show_message(0x4004B);
                } else if (army_org_squad_has_protected_leader(legion->squads[0])) {
                    army_org_show_message(0x40049);
                /* A smaller commander allowance requires a reply before changing the player row. */
                } else if (army_org_count_squad_soldier_slots(SQUAD_ID(WORK)) + 1 < legion->count) {
                    PHASE(WORK) = 9;
                    army_org_show_message(0x6001B);
                } else {
                    allowed++;
                }
            } else {
                allowed++;
            }
            if (allowed) {
                army_org_play_sound_effect(0);
                /* Write the actual legion first. Keep the preview in sync for the next placement. */
                army_org_assign_squad_to_legion_slot(LEGION_ID(WORK), SQUAD_ID(WORK), SLOT(WORK));
                copy_legion(WORK);
                resume_squad_list();
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            resume_squad_list();
        } else {
            army_org_move_legion_slot_cursor(10);
            if (army_org_read_menu_direction() < 0) {
                army_org_update_primary_selection(0, 1);
            }
        }
        break;
    case 9:
        /* A nonzero reply preserves the layout and returns to destination selection. */
        if (!WORK[0x9B]) {
            legion = &LEGION(WORK);
            army_org_assign_squad_to_legion_slot(LEGION_ID(WORK), SQUAD_ID(WORK), SLOT(WORK));
            army_org_trim_legion_to_commander_capacity((u8 *)legion);
            copy_legion(WORK);
            PHASE(WORK) = 6;
            WORK[0x9A] = 0;
        } else {
            PHASE(WORK) = 8;
        }
        break;
    case 99:
        /* A populated commander slot indicates a preview that still needs finalization. */
        if (PREVIEW_LEGION(WORK).squads[0] != ARMY_ORG_EMPTY_SLOT) {
            func_000da964(LEGION_ID(WORK));
            army_org_clear_squad_flags(0x80, 0);
            func_000da730();
        }
        army_org_reset_menu_after_action();
        break;
    }
}

/* === Detach a squad or disband a legion === */
/* Select page 4 in the supplied menu and restore legion list input. */
static inline void open_legion_list(u8 *menu)
{
    u8 *active;

    menu[0x14D] = 0;
    active = WORK;
    MENU(menu)->field_136 = 8;
    MENU(active)->field_130 = 8;
    func_000BA2C0(0, 4);
    WORK[0x609] = 3;
}

/*
 * Release a subordinate immediately or ask before disbanding from slot
 * zero. Both paths leave the squads themselves intact. After disbanding,
 * rebuild the selection if another legion remains, otherwise exit.
 */
void army_org_update_legion_removal_menu(void)
{
    u8 *menu = WORK;
    ArmyOrgLegion *legion;
    u16 buttons;
    u16 squad;

    switch (PHASE(menu)) {
    case 0:
        if (((ArmyOrgWorkspace *)menu)->legion_count == 0) {
            PHASE(menu) = 99;
            army_org_show_message(0x4000A);
        } else {
            PHASE(menu)++;
            army_org_show_message(0x50013);
        }
        break;
    case 1:
        open_legion_list(menu);
        PHASE(WORK) = 3;
        goto show_legions;
    case 2:
        open_legion_list(menu);
        army_org_count_unlocked_legions();
        army_org_refresh_selection_panel();
        PHASE(WORK) = 4;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 3:
show_legions:
        army_org_count_unlocked_legions();
        if (!army_org_find_window(0)) {
            army_org_create_selection_panel();
        }
        PHASE(WORK)++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            D_801939D6 = LEGION_ID(menu);
            func_000c4a40(menu + 0x610, 4);
            army_org_push_menu_state(13, 1, 0);
        } else if (buttons & 0x8000) {
            if (LEGION(menu).flags & 0x10) {
                army_org_show_message(0x4005C);
            } else {
                army_org_play_sound_effect(6);
                PHASE(WORK)++;
                if (WORK[0x9E]) {
                    WORK[0x9E] = 0;
                    army_org_show_message(0x50007);
                }
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_reset_menu_after_action();
        } else {
            army_org_update_default_selection();
        }
        break;
    case 5:
        {
            u8 *active;
            u16 old_mode, position;
            old_mode = menu[0x14D];
            menu[0x14D] = 2;
            position = MENU(menu)->field_13A;
            active = WORK;
            MENU(menu)->field_140 = old_mode;
            MENU(menu)->field_13C = position;
            MENU(active)->slot = 0;
        }
        army_org_refresh_selection_panel();
        army_org_set_direction_cursor(32, 180, 1);
        PHASE(WORK)++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 6:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            squad = LEGION(menu).squads[SLOT(menu)];
            if (squad >= 0x80) {
                army_org_play_sound_effect(7);
            } else {
                SQUAD_ID(menu) = squad;
                D_801939D5 = squad;
                func_000c4a40(menu + 0x610, 2);
                army_org_push_menu_state(13, 1, 0);
            }
        } else if (buttons & 0x8000) {
            /* Check the lock again because the active legion can change while choosing a slot. */
            if (LEGION(menu).flags & 0x10) {
                army_org_show_message(0x4005C);
            } else {
                /* The commander cannot be detached alone. A protected leader blocks disbanding. */
                if (!SLOT(menu)) {
                    if (army_org_squad_has_protected_leader(LEGION(menu).squads[0])) {
                        army_org_show_message(0x4004A);
                        break;
                    }
                    if (!SLOT(WORK)) {
                        PHASE(WORK)++;
                        army_org_show_message(0x6001C);
                        break;
                    }
                }
                legion = &LEGION(WORK);
                if (legion->squads[SLOT(WORK)] == ARMY_ORG_EMPTY_SLOT) {
                    army_org_play_sound_effect(7);
                } else {
                    army_org_play_sound_effect(0);
                }
                /*
                 * Detach clears the squad link and member bit 0x20 and returns one
                 * independent squad. Removing 1 pulls 3 into 1, and removing 2 pulls
                 * 4 into 2. An empty slot skips those writes but still reaches the
                 * movement, field_0B and list refreshes below.
                 */
                army_org_detach_legion_squad(LEGION_ID(WORK), SLOT(WORK));
                legion->field_0A = func_000bd26c(LEGION_ID(WORK));
                legion->field_0B = army_org_calc_legion_field_0b(LEGION_ID(WORK));
                army_org_build_independent_squad_list();
                WORK[0x609] = 3;
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_set_direction_cursor(0, 0, 0);
            {
                u8 *changed = WORK;
                u8 old_mode;
                old_mode = changed[0x14D];
                MENU(changed)->field_156 = 0;
                changed[0x14D] = 0;
                MENU(changed)->field_140 = old_mode;
            }
            army_org_refresh_selection_panel();
            PHASE(WORK) = 3;
            army_org_push_menu_state(10, 0, 0);
        } else {
            army_org_move_legion_slot_cursor(LEGION_ID(menu));
            if (army_org_read_menu_direction() < 0) {
                /* Temporarily switch from slot mode 2 to list mode 0 to change the active legion. */
                WORK[0x14D] = 0;
                army_org_update_list_selection(0, 0, 1);
                WORK[0x14D] = 2;
            }
        }
        break;
    case 7:
        /* Zero releases every occupied slot and decrements the legion count once. */
        if (!menu[0x9B]) {
            army_org_disband_legion(LEGION_ID(menu));
            army_org_build_independent_squad_list();
            WORK[0x609] = 3;
            army_org_set_direction_cursor(0, 0, 0);
            if (ARMY_ORG_WORKSPACE->legion_count) {
                if (!LEGION(WORK).count) {
                    army_org_normalize_list_cursor((struct ListMenu *)(WORK + 0x134));
                    MENU(WORK)->field_184 = MENU(WORK)->field_13A;
                }
                army_org_compact_squad_order();
                army_org_compact_legion_order();
                army_org_build_legion_list();
                army_org_build_independent_squad_list();
                army_org_normalize_list_cursor((struct ListMenu *)(WORK + 0x134));
                PHASE(WORK) = 2;
            } else {
                PHASE(WORK) = 99;
            }
        } else {
            PHASE(menu)--;
        }
        break;
    case 99:
        army_org_reset_menu_after_action();
        break;
    }
}

/* === Formation choice === */
/* Return the current page position at +0x1B08 plus the page stride of 0x5C. */
static inline s32 *page_position(u8 *base)
{
    s32 page_offset = PAGE_INDEX(base) * (s32)sizeof(ArmyOrgMenuPage);
    u8 *address = base + page_offset;
    return (s32 *)(address + 0x1B08);
}

/*
 * Edit the formation number in field_07 independently of squad order.
 * The page uses zero based positions. Confirm stores position plus one
 * after a second lock check. Back closes the page without a write.
 */
void army_org_update_legion_formation_menu(void)
{
    u8 *menu = g_army_org_workspace;
    ArmyOrgMenuPage *page;
    s32 direction;
    s32 done;
    u16 previous_legion;
    u16 buttons;

    switch (PHASE(menu)) {
    case 0:
        if (!((ArmyOrgWorkspace *)menu)->legion_count) {
            PHASE(menu) = 99;
            army_org_show_message(0x4000A);
        } else {
            PHASE(menu)++;
            army_org_show_message(0x50014);
        }
        break;
    case 1:
        MENU(menu)->field_136 = 8;
        MENU(menu)->field_156 = 0;
        func_000BA2C0(0, 4);
        g_army_org_workspace[0x14D] = 0;
        g_army_org_workspace[0x609] = 3;
        MENU(g_army_org_workspace)->field_130 = 8;
        PHASE(g_army_org_workspace)++;
        /* fall through */
    case 2:
        army_org_count_unlocked_legions();
        army_org_create_selection_panel();
        PHASE(g_army_org_workspace)++;
        break;
    case 3:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            D_801939D6 = LEGION_ID(menu);
            func_000c4a40(menu + 0x610, 4);
            army_org_push_menu_state(13, 1, 0);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(g_army_org_workspace) = 99;
        } else if (buttons & 0x8000) {
            if (LEGION(menu).flags & 0x10) {
                army_org_show_message(0x4005D);
            } else {
                army_org_play_sound_effect(6);
                MENU(g_army_org_workspace)->field_144 = 180;
                PAGE_INDEX(g_army_org_workspace)++;
                /*
                 * The 6 selects a layout. The loader counts entries with nonnegative
                 * x coordinates among eight elements to determine the wrap limit.
                 */
                army_org_load_menu_page(PAGE_INDEX(g_army_org_workspace), 6, 0);
                *page_position(g_army_org_workspace) = LEGION(g_army_org_workspace).field_07 - 1;
                MENU(g_army_org_workspace)->field_1BCC = 1;
                army_org_set_direction_cursor(32, 32, 1);
                PHASE(g_army_org_workspace)++;
                if (g_army_org_workspace[0x9E]) {
                    g_army_org_workspace[0x9E] = 0;
                    army_org_show_message(0x50008);
                }
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 4:
        done = 0;
        page = &PAGE(menu);
        direction = army_org_read_menu_direction();
        /* Directions 3 and 2 wrap forward and backward before button actions are tested. */
        if (direction == 3) {
            if (++page->position >= page->count) {
                page->position = 0;
            }
            army_org_play_sound_effect(2);
        } else if (direction == 2) {
            if (--page->position < 0) {
                page->position = page->count - 1;
            }
            army_org_play_sound_effect(2);
        } else if (D_800E8100 & 0x1000) {
            army_org_play_sound_effect(16);
            /* Help uses the page position directly, before conversion to the stored number. */
            army_org_show_message(page->position | 0x120000);
        } else if (D_800E8100 & 0x8000) {
            if (LEGION(g_army_org_workspace).flags & 0x10) {
                army_org_show_message(0x4005D);
            } else {
                army_org_play_sound_effect(0);
                LEGION(g_army_org_workspace).field_07 = page->position + 1;
                done = 1;
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            done = 1;
        } else if (army_org_read_menu_direction() < 0) {
            previous_legion = MENU(g_army_org_workspace)->legion_index;
            army_org_update_primary_selection(0, 1);
            if (previous_legion != MENU(g_army_org_workspace)->legion_index) {
                /* Switching legions loads the new selection over the pending choice. */
                *page_position(g_army_org_workspace) = LEGION(g_army_org_workspace).field_07 - 1;
            }
        }
        if (done) {
            army_org_set_direction_cursor(0, 0, 0);
            MENU(g_army_org_workspace)->field_1BCC = 0;
            PAGE_INDEX(g_army_org_workspace)--;
            PHASE(g_army_org_workspace)--;
        }
        break;
    case 99:
        PAGE_INDEX(menu) = 1;
        MENU(menu)->field_1BCC = 0;
        *page_position(menu) = 3;
        army_org_save_selection_and_load_menu_page(PAGE_INDEX(menu), 3);
        army_org_reset_menu_after_action();
        break;
    }
}

/* === Swap or move legion slots === */
/*
 * Copy legion into the preview in menu and try exchanging the saved
 * and current slots. Return one for a missing or ineligible commander
 * or a broken support pair, zero otherwise. Capacity is tested separately
 * on confirm, so a valid preview can still lead to a trimming prompt.
 */
static inline u8 update_preview(u8 *legion, u8 *menu)
{
    u8 *preview, *slot;
    u8 squad, leader, invalid;

    preview = (u8 *)&PREVIEW_LEGION(menu);
    bcopy(legion, preview, sizeof(ArmyOrgLegion));
    /* Offset the row by the selected slot, then SQUAD_SLOT adds the two header bytes. */
    slot = &preview[SLOT(WORK)];
    squad = SQUAD_SLOT(slot, 0);
    SQUAD_SLOT(slot, 0) = SQUAD_SLOT(preview, SAVED_SLOT(WORK));
    SQUAD_SLOT(preview, SAVED_SLOT(WORK)) = squad;

    leader = PREVIEW_LEGION(menu).squads[0];
    invalid = 0;
    if (leader == ARMY_ORG_EMPTY_SLOT || !(u8)army_org_squad_leader_has_legion_leadership(leader)) {
        invalid = 1;
    } else {
        /* A gap at 1 forbids an occupant at 3. The same dependency holds for 2 and 4. */
        if ((PREVIEW_LEGION(menu).squads[1] == ARMY_ORG_EMPTY_SLOT &&
             PREVIEW_LEGION(menu).squads[3] != ARMY_ORG_EMPTY_SLOT) ||
            (PREVIEW_LEGION(menu).squads[2] == ARMY_ORG_EMPTY_SLOT &&
             PREVIEW_LEGION(menu).squads[4] != ARMY_ORG_EMPTY_SLOT)) {
            invalid++;
        }
    }
    return invalid;
}

/*
 * Pick an occupied source in phase 5 and a different destination in
 * phase 6. An empty destination can receive a squad if the resulting
 * layout passes the checks. Normal swaps preserve count. Phase 7 can
 * also remove squads if a new commander supports fewer of them.
 */
void army_org_update_legion_slot_swap_menu(void)
{
    u16 current_legion;
    s16 cancel_x, cancel_y, cancel_w, cancel_h;
    s16 finish_x, finish_y, finish_w, finish_h;
    s16 confirm_x, confirm_y, confirm_w, confirm_h;
    s16 inspected_squad;
    s16 phase;
    s32 old_squad;
    u8 invalid;
    s32 changed;
    u16 cursor;
    u16 position;
    u16 target_slot;
    u16 next_menu;
    u16 next_page;
    u8 *preview_menu;
    u8 *window;
    u8 *status_menu;
    u8 *preview;
    u8 *preview_slot;
    u8 swap_squad;
    u8 leader;
    u8 displaced;
    u8 destination_squad;
    u8 source_squad;
    u8 legion_flags;
    u8 inspect_id;
    u8 selected_squad;
    u8 previous_mode;
    u8 *highlight_row;
    u8 *legion_rows;
    u8 *legion;
    u8 *highlight;
    u8 *cancel_row;
    u8 *commit_row;
    u8 *legion_slot;

    phase = PHASE(WORK);
    switch (phase) {
    case 0:
        if (ARMY_ORG_WORKSPACE->legion_count == 0) {
            PHASE(WORK) = 99;
            army_org_show_message(0x4000A);
            return;
        }
        PHASE(WORK) = phase + 1;
        army_org_show_message(0x50015);
        return;
    case 1:
        SH(WORK, 0x136) = 8;
        func_000BA2C0(0, 4);
        {
            u8 *menu, *flags, *active;
            WORK[0x14D] = 0;
            menu = WORK;
            menu[0x609] = 3;
            flags = WORK;
            SH(menu, 0x130) = 8;
            flags[0x9C] = 1;
            active = WORK;
            SH(active, 0x19A) = 0;
            PHASE(active)++;
        }

    /* Fall through to refresh the list. */
    case 2:
        army_org_count_unlocked_legions();
        army_org_create_selection_panel();
        WORK[0x9A] = 0;
        PHASE(WORK)++;
        return;
    case 3:
        if (D_800E8100 & 0x1000) {
            D_801939D6 = (u8)LEGION_ID(WORK);
            func_000c4a40(WORK + 0x610, 4);
            army_org_push_menu_state(13, 1, 0);
            return;
        }
        if (D_800E8100 & 0x8000) {
            {
                u8 *menu = WORK;
                s32 index = LEGION_ID(menu);
                legion_flags = ((ArmyOrgWorkspace *)menu)->legions[index].flags;
            }
            /* A lock displays a message. A separate 0x80 mark rejects with sound alone. */
            if (legion_flags & ARMY_ORG_FLAG_LOCKED) {
                army_org_show_message(0x4005E);
                return;
            }
            if (legion_flags & 0x80) {
                army_org_play_sound_effect(7);
                return;
            }
            army_org_play_sound_effect(6);
            PHASE(WORK)++;
            if (WORK[0x9E] == 0) {
                return;
            }
            WORK[0x9E] = 0;
            army_org_show_message(0x50009);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(WORK) = 99;
            return;
        }
        army_org_update_default_selection();
        return;
    case 4: {
        u8 *menu;
        /* Mark the squad containing member 1 before the player chooses a source. */
        source_squad = army_org_find_member_squad(1);
        menu = WORK;
        highlight_row = menu + source_squad * sizeof(ArmyOrgSquad);
    }
        highlight_row[0x117D] |= 0x80;
        {
            u8 *menu = WORK;
            u16 old_mode = menu[0x14D];
            u16 position = MENU(menu)->field_13A;
            menu[0x14D] = 2;
            MENU(menu)->field_140 = old_mode;
            MENU(menu)->field_13C = position;
        }
        army_org_refresh_selection_panel();
        army_org_set_direction_cursor(0x20, 0xB4, 1);
        PHASE(WORK)++;
    /* Fall through to handle the current input. */
    case 5:
        if (D_800E8100 & 0x1000) {
            {
                u8 *menu = WORK;
                int index = LEGION_ID(menu);
                u8 *legion = menu + index * sizeof(ArmyOrgLegion);
                int selected = SLOT(menu);
                inspect_id = (legion + selected)[0x10D6];
            }
            if (inspect_id >= 0x80) {
                army_org_play_sound_effect(7);
                return;
            }
            inspected_squad = inspect_id;
            SH(WORK, 0x18C) = inspected_squad;
            D_801939D5 = (u8)inspected_squad;
            func_000c4a40(WORK + 0x610, 2);
            next_menu = 13;
            next_page = 1;
            army_org_push_menu_state(next_menu, next_page, 0U);
            return;
        }
        if (D_800E8100 & 0x8000) {
            cursor = SLOT(WORK);
            legion_rows = WORK + (LEGION_ID(WORK) * sizeof(ArmyOrgLegion));
            /* At this row stride, +0x10D5 holds flags and +0x10D6 starts the five squad IDs. */
            if ((legion_rows + cursor)[0x10D6] == ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(7);
                return;
            }
            if (legion_rows[0x10D5] & ARMY_ORG_FLAG_LOCKED) {
                army_org_show_message(0x4005E);
                return;
            }
            /* Check a protected commander both when leaving slot zero and when moving into it. */
            if (cursor == 0 && army_org_squad_has_protected_leader(legion_rows[0x10D6])) {
                army_org_show_message(0x40049);
                return;
            }
            army_org_play_sound_effect(6);
            {
                u8 *menu = WORK;
                current_legion = LEGION_ID(menu);
                legion = (u8 *)&((ArmyOrgWorkspace *)menu)->legions[current_legion];
                position = SLOT(menu);
                /* Save the slot number for the exchange. Mark the squad itself at row offset 1. */
                SAVED_SLOT(menu) = position;
                selected_squad = SQUAD_SLOT(legion, position);
            }
            if (selected_squad != ARMY_ORG_EMPTY_SLOT) {
                highlight = WORK + (selected_squad * sizeof(ArmyOrgSquad));
                highlight[0x117D] |= 0x80;
            }
            window = army_org_find_window(0);
            army_org_transition_window_callback(window, func_000A0DAC,
                0x18, SH(window, 0x12), 0x9A, (s16)(WORD(window, 0x10) + 0x30));
            army_org_open_animated_window(2U, 0xAU, army_org_draw_legion_slot_summary,
                0x120, 0x14, 0x128, 0x1C, 0xA6, 0x14, 0x128, 0x44);
            army_org_set_direction_cursor(0, 0, 0);
            WORK[0xA2] = 1;
            WORK[0x9A] = 1;
            PHASE(WORK)++;
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            {
                s32 picked = army_org_find_member_squad(1);
                u8 *menu = WORK;
                u8 *squad = menu + (u8)picked * sizeof(ArmyOrgSquad);
                squad[0x117D] &= 0x7F;
            }
            {
                u8 *menu = WORK;
                previous_mode = menu[0x14D];
                WORK[0x14D] = 0;
                SH(menu, 0x140) = previous_mode;
            }
            army_org_refresh_selection_panel();
            army_org_set_direction_cursor(0, 0, 0);
            PHASE(WORK) -= 2;
            army_org_push_menu_state(10, 0, 0);
            return;
        }
        army_org_move_legion_slot_cursor(LEGION_ID(WORK));
        if (army_org_read_menu_direction() >= 0) {
            return;
        }
        WORK[0x14D] = 0;
        army_org_update_list_selection(0, 0U, 1U);
        WORK[0x14D] = 2U;
        return;
    case 6:
        changed = 0;
        current_legion = LEGION_ID(WORK);
        legion = (u8 *)&ARMY_ORG_WORKSPACE->legions[current_legion];
        if (D_800E8100 & 0x8000) {
            target_slot = SLOT(WORK);
            if (SAVED_SLOT(WORK) == target_slot) {
                army_org_play_sound_effect(7);
            } else if (target_slot == 0 &&
                       army_org_squad_has_protected_leader(ARMY_ORG_WORKSPACE->legions[current_legion].squads[0])) {
                army_org_show_message(0x40049);
            } else {
                /* Rebuild the proposed layout from the active row for the confirmation checks. */
                preview_menu = WORK;
                preview = (u8 *)&PREVIEW_LEGION(preview_menu);
                source_squad = SQUAD_SLOT(legion, SAVED_SLOT(preview_menu));
                bcopy(legion, preview, sizeof(ArmyOrgLegion));
                preview_slot = &preview[SLOT(WORK)];
                swap_squad = SQUAD_SLOT(preview_slot, 0);
                SQUAD_SLOT(preview_slot, 0) = SQUAD_SLOT(preview, SAVED_SLOT(WORK));
                SQUAD_SLOT(preview, SAVED_SLOT(WORK)) = swap_squad;

                /* Here leader is the squad ID in slot zero. Its own leader must qualify to command. */
                leader = PREVIEW_LEGION(preview_menu).squads[0];
                if (leader == ARMY_ORG_EMPTY_SLOT) {
                    army_org_show_message(0x40043);
                } else if (!(u8)army_org_squad_leader_has_legion_leadership(leader)) {
                    army_org_show_message(0x4003A);
                } else if ((PREVIEW_LEGION(preview_menu).squads[1] == ARMY_ORG_EMPTY_SLOT &&
                            PREVIEW_LEGION(preview_menu).squads[3] != ARMY_ORG_EMPTY_SLOT) ||
                           (PREVIEW_LEGION(preview_menu).squads[2] == ARMY_ORG_EMPTY_SLOT &&
                            PREVIEW_LEGION(preview_menu).squads[4] != ARMY_ORG_EMPTY_SLOT)) {
                    /* Repeat both support checks from update_preview so a failure can select its message. */
                    army_org_show_message(0x40008);
                } else if (army_org_count_squad_soldier_slots(preview[2]) + 1 <
                           (s32)((ArmyOrgLegion *)legion)->count) {
                    /* Byte 2 holds the proposed commander. Ask with 0x4001B if its capacity falls short. */
                    PHASE(WORK)++;
                    army_org_show_message(0x4001B);
                } else {
                    if (source_squad != ARMY_ORG_EMPTY_SLOT) {
                        ARMY_ORG_WORKSPACE->squads[source_squad].flags &= 0x7F;
                    }
                    if (SLOT(WORK) != SAVED_SLOT(WORK)) {
                        army_org_play_sound_effect(0);
                        /* Apply the two slot writes and derive capacity from the resulting commander. */
                        legion_slot = legion + SLOT(WORK);
                        displaced = SQUAD_SLOT(legion_slot, 0);
                        SQUAD_SLOT(legion_slot, 0) = SQUAD_SLOT(legion, SAVED_SLOT(WORK));
                        SQUAD_SLOT(legion, SAVED_SLOT(WORK)) = displaced;
                        changed++;
                        ((ArmyOrgLegion *)legion)->capacity =
                            (s8)(army_org_count_squad_soldier_slots(((ArmyOrgLegion *)legion)->squads[0]) + 1);
                        army_org_set_direction_cursor(0x20, 0xB4, 1);
                        WORK[0x9A] = 0;
                        PHASE(WORK)--;
                    }
                }
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            WORK[0x9A] = 0;
            /* Back clears the source highlight and closes the comparison without exchanging slots. */
            source_squad = SQUAD_SLOT(legion, SAVED_SLOT(WORK));
            if (source_squad != ARMY_ORG_EMPTY_SLOT) {
                cancel_row = WORK + (source_squad * sizeof(ArmyOrgSquad));
                cancel_row[0x117D] &= 0x7F;
            }
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&cancel_x, &cancel_y, &cancel_w, &cancel_h);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary,
                cancel_x, cancel_y, cancel_w, cancel_h);
            army_org_set_direction_cursor(0x20, 0xB4, 1);
            WORK[0x9A] = 0;
            PHASE(WORK)--;
            army_org_push_menu_state(10, 0, 0);
        } else {
            army_org_move_legion_slot_cursor(current_legion);
        }

        status_menu = WORK;
        if (PHASE(status_menu) == 6) {
            /* While choosing a destination, +0xA2 mirrors the structural preview failure. */
            invalid = update_preview(legion, status_menu);
            WORK[0xA2] = invalid != 0;
        }
        if (changed == 0) {
            return;
        }
        window = army_org_find_window(0);
        army_org_get_selection_panel_bounds(&finish_x, &finish_y, &finish_w, &finish_h);
        army_org_close_window_by_id(2);
        army_org_transition_window_callback(window, army_org_draw_selection_summary,
            finish_x, finish_y, finish_w, finish_h);
        next_menu = 0xA;
        next_page = 0;
        army_org_push_menu_state(next_menu, next_page, 0U);
        return;
    case 7:
        /* Declining the reduction returns to destination selection with the source still saved. */
        if (WORK[0x9B] == 0) {
            legion = WORK + ((LEGION_ID(WORK) * sizeof(ArmyOrgLegion)) +
                             ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, legions));
            source_squad = SQUAD_SLOT(legion, SAVED_SLOT(WORK));
            destination_squad = SQUAD_SLOT(legion, SLOT(WORK));
            old_squad = source_squad;
            if (old_squad != ARMY_ORG_EMPTY_SLOT) {
                commit_row = WORK + (old_squad * sizeof(ArmyOrgSquad));
                commit_row[0x117D] &= 0x7F;
            }
            SQUAD_SLOT(legion, SLOT(WORK)) = source_squad;
            SQUAD_SLOT(legion, SAVED_SLOT(WORK)) = destination_squad;
            /*
             * This first capacity uses the old destination. The trim helper
             * recomputes it from the actual new slot zero before dropping squads.
             * Refresh both derived bytes after any removals.
             */
            ((ArmyOrgLegion *)legion)->capacity = (s8)(army_org_count_squad_soldier_slots(destination_squad) + 1);
            army_org_trim_legion_to_commander_capacity(legion);
            ((ArmyOrgLegion *)legion)->field_0B = army_org_calc_legion_field_0b(LEGION_ID(WORK));
            ((ArmyOrgLegion *)legion)->field_0A = func_000bd26c(LEGION_ID(WORK));
            window = army_org_find_window(0);
            army_org_get_selection_panel_bounds(&confirm_x, &confirm_y, &confirm_w, &confirm_h);
            army_org_close_window_by_id(2);
            army_org_transition_window_callback(window, army_org_draw_selection_summary,
                confirm_x, confirm_y, confirm_w, confirm_h);
            WORK[0x609] = 3;
            PHASE(WORK) -= 2;
            army_org_push_menu_state(10, 0, 0);
            return;
        }
        PHASE(WORK) = phase - 1;
        return;
    case 99:
        army_org_reset_menu_after_action();
        return;
    }
}

/* === Commit and allocate legion rows === */
/*
 * Copy draft 10 into the chosen legion index and establish the links
 * in both directions. Allocate a number, select formation 1, compute
 * the two derived bytes and update legion order.
 */
static void army_org_commit_legion(u16 legion)
{
    int slot;
    ArmyOrgLegion *row;
    bcopy(&ARMY_ORG_WORKSPACE->legions[10], &ARMY_ORG_WORKSPACE->legions[legion], sizeof(ArmyOrgLegion));
    for (slot = 0; slot < 5; slot++) {
        u8 squad = ARMY_ORG_WORKSPACE->legions[legion].squads[slot];
        if (squad != 0xFF) {
            ARMY_ORG_WORKSPACE->squads[squad].legion = legion;
            /* Charge the independent count only on the transition to assigned bit 0x08. */
            if (!(ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
                ARMY_ORG_WORKSPACE->independent_squads--;
            }
            ARMY_ORG_WORKSPACE->squads[squad].flags |= 8;
            /* Set member bit 0x20 for IDs other than zero and 0xFF. */
            army_org_mark_squad_members_in_legion(squad);
        }
    }
    ARMY_ORG_WORKSPACE->legion_count++;
    row = &ARMY_ORG_WORKSPACE->legions[legion];
    row->number = func_000da69c();
    row->flags = 0;
    row->field_07 = 1;
    /*
     * Movement uses five squad field_1D values with zero for gaps.
     * field_0B equals 11 minus the number of occupied slots. The workspace
     * packer writes these to move_type and field_0A respectively.
     */
    row->field_0A = func_000bd26c(legion);
    row->field_0B = army_org_calc_legion_field_0b(legion);
    army_org_compact_legion_order();
}

/* Return the first zero count index among ten rows, or 10 if the scan runs out. */
static u8 func_000da66c(void) {
    s32 i;
    for (i = 0; i < 10; i++) {
        if (ARMY_ORG_WORKSPACE->legions[i].count == 0) {
            break;
        }
    }
    return i;
}

/*
 * Return the first unused number from 1 through 6, or 7 if all are used.
 * The six byte map assumes a nonzero number on an occupied row is in range.
 */
static u8 func_000da69c(void) {
    u8 used[6];
    s32 i;
    bzero(used, 6);
    for (i = 0; i < 10; i++) {
        ArmyOrgLegion *sq = &ARMY_ORG_WORKSPACE->legions[i];
        if (sq->count != 0 && sq->number != 0) {
            used[sq->number - 1] = 1;
        }
    }
    for (i = 0; i < 6; i++) {
        if (used[i] == 0) {
            break;
        }
    }
    return i + 1;
}

/* === Draft cleanup and squad links === */
/*
 * Reset row 10 for reuse. Set source and all squad IDs to 0xFF.
 * The flags and movement byte field_0A are left as they were.
 */
static void func_000da730(void) {
    ArmyOrgWorkspace *s = ARMY_ORG_WORKSPACE;
    s32 none;
    s32 i;
    s->legions[10].capacity = 0;
    s->legions[10].count = 0;
    s->legions[10].field_07 = 0;
    none = 0xFF;
    s->legions[10].source = 0xFF;
    s->legions[10].field_0B = 0;
    s->legions[10].field_0C = 0;
    s->legions[10].number = 0;
    {
        /* Start four bytes into the row so successive squads[0] stores clear slots 4 through 0. */
        ArmyOrgLegion *p = (ArmyOrgLegion *)((u8 *)&s->legions[10] + 4);
        for (i = 4; i >= 0; i--) {
            p->squads[0] = none;
            p = (ArmyOrgLegion *)((u8 *)p - 1);
        }
    }
}

/* Unlink occupied player squads still pointing to row 10 and clear their assigned bit. */
static void func_000da77c(void) {
    s32 i;
    for (i = 0; i < 0x1E; i++) {
        ArmyOrgSquad *g = &ARMY_ORG_WORKSPACE->squads[i];
        if (g->leader != 0xFF && g->legion == 10) {
            g->legion = 0xFF;
            g->flags &= 0xF7;
        }
    }
}

/*
 * Place squad sq in slot of legion g after caller validation. Unlink
 * any occupant first, so a replacement leaves the count unchanged.
 * Only slot zero sets capacity. Assignment flag 0x08 and member links
 * are completed later by the creation or edit finalizer.
 */
static void army_org_assign_squad_to_legion_slot(u16 g, u16 sq, u16 slot) {
    ArmyOrgLegion *gr = &ARMY_ORG_WORKSPACE->legions[g];
    if (gr->squads[slot] != 0xFF) {
        ARMY_ORG_WORKSPACE->squads[gr->squads[slot]].legion = 0xFF;
        /* Clear old member links while this slot still holds the outgoing squad ID. */
        func_000daa84(g, slot);
        /* A pending squad may still be counted as independent. Only add back an assigned one. */
        if (ARMY_ORG_WORKSPACE->squads[gr->squads[slot]].flags & 8) {
            ARMY_ORG_WORKSPACE->independent_squads++;
        }
        ARMY_ORG_WORKSPACE->squads[gr->squads[slot]].flags = 0;
        gr->count--;
        army_org_build_independent_squad_list();
    }
    if (slot == 0) {
        gr->capacity = army_org_count_squad_soldier_slots(sq) + 1;
    }
    ARMY_ORG_WORKSPACE->squads[sq].legion = g;
    gr->count++;
    gr->squads[slot] = sq;
    /* Mark the incoming squad with 0x80 and pending bit 0x02 together. */
    ARMY_ORG_WORKSPACE->squads[sq].flags |= 0x82;
}

/*
 * Finalize the existing legion at this index. Reconcile each occupied
 * squad and its members, recompute derived bytes and rebuild orders
 * and selection lists. Keep the legion number, formation and total count.
 */
static void func_000da964(u16 legion)
{
    int slot;
    ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[legion];
    for (slot = 0; slot < 5; slot++) {
        u8 squad = row->squads[slot];
        if (squad != 0xFF) {
            ARMY_ORG_WORKSPACE->squads[squad].legion = legion;
            if (!(ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
                ARMY_ORG_WORKSPACE->independent_squads--;
            }
            ARMY_ORG_WORKSPACE->squads[squad].flags |= 8;
            army_org_mark_squad_members_in_legion(squad);
        }
    }
    row->field_0A = func_000bd26c(legion);
    row->field_0B = army_org_calc_legion_field_0b(legion);
    army_org_compact_squad_order();
    army_org_compact_legion_order();
    army_org_build_legion_list();
    army_org_build_independent_squad_list();
}

/* Clear member bit 0x20 across the nine cells of slot k in legion index sq. */
static void func_000daa84(u8 sq, u8 k) {
    ArmyOrgLegion *e = &ARMY_ORG_WORKSPACE->legions[sq];
    ArmyOrgSquad *g = &ARMY_ORG_WORKSPACE->squads[e->squads[k]];
    s32 i;
    for (i = 0; i < 9; i++) {
        u8 m = g->members[i];
        if (m != 0xFF) {
            u8 *p = g_army_org_workspace + (m * sizeof(ArmyOrgMember) + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members));
            *p &= 0xDF;
        }
    }
}
