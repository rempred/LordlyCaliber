/*
 * Army organization selection, roster camera and formation drawing masks.
 *
 * The two ArmyOrgSelectionCursor records at +0x134 and +0x154 hold list positions.
 * ArmyOrgSelection maps those positions to member, squad and legion IDs at +0x18A through
 * +0x18E. A legion column (+0x198) and formation cell (+0x19A) can refine the same
 * selection without moving the list cursor.
 *
 * When changing roster spacing, keep the signed grid origin at +0x186, the camera floats at
 * +0x5F0 and the projections in army_org_roster_layout.c in sync. For large members, edit
 * the draw masks here and check placement and slot cost separately.
 */

#include "common/types.h"
#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_six_column_projection.h"

typedef struct {
    u8 reserved_000[0x92];
    s8 field_92, field_93, field_94, field_95;
    u8 field_96;
    u8 layout;
    u8 reserved_098;
    u8 detail_open;
    u8 reserved_09A[0xA4 - 0x9A];
    u16 flags_A4;
    u8 reserved_0A6[0x130 - 0xA6];
    u16 flags;
    u8 reserved_132[2];
    ArmyOrgSelectionCursor lists[2];
    u8 reserved_174[0x182 - 0x174];
    u16 page;
    u16 selection;
    u16 first;
    u8 reserved_188[2];
    s16 member;
    u8 reserved_18C[0x198 - 0x18C];
    u16 legion_slot;
    u16 formation_slot;
    u8 reserved_19C[4];
    u16 previous_legion_slot;
    u16 previous_formation_slot;
    u16 previous_member;
    u16 field_1A6;
    u8 reserved_1A8[0x2C0 - 0x1A8];
    s32 independent_squads;
    u8 reserved_2C4[0x5DC - 0x2C4];
    s32 legion_count;
    u8 reserved_5E0[0x5EA - 0x5E0];
    u16 focus_index;
    u8 reserved_5EC[4];
    float base_x;
    float base_y;
    float cur_x;
    float cur_y;
    float step_x;
    float step_y;
    u8 lerp_steps;
    u8 reserved_609;
    u8 reset_lerp;
    u8 reserved_60B[0x10A8 - 0x60B];
    s8 indicator_flag;
    u8 reserved_10A9[0x1872 - 0x10A9];
    ArmyOrgMember members[256];
} CameraWorkspace;

typedef float f32;

typedef struct {
    s16 x, y;
} CellOrigin;

extern const s32 D_801EF160[];
extern const s16 D_801EF188[];
extern const float D_801EF194[][2];
extern u16 D_800E79BC;
extern CellOrigin D_801EE38C[];

extern u8 army_org_handle_roster_preview_input(void);
extern void func_000B0BFC(s32 index, s32 direction);
extern void func_000c6fe8(u16 member);
extern u8 *army_org_find_window(s32 id);
extern void army_org_refresh_selection_panel(void);
void army_org_project_roster_legion_member(float *x, float *y, s32 i, s32 slot_index);
void army_org_project_roster_grid_slot(float *x, float *y, s32 index);
void army_org_project_roster_view_anchor(float *x, float *y);
void army_org_project_four_column_focus(float *x, float *y, s32 index);
void army_org_update_cursor_bob(s32 x, s32 y, s32 enabled);

s32 army_org_read_menu_direction(void);
s32 army_org_read_alternate_direction(void);
void army_org_project_member_list_entry(float *outX, float *outY, int index);
void army_org_project_independent_squad(f32 *x, f32 *y, s32 n);
static void func_000b3704(f32 *x, f32 *y, s32 i);

/* === List input and selection === */

/* Update list zero with the menu direction masks and no preview action check. */
void army_org_update_default_selection(void)
{
    army_org_update_list_selection(0, 0, 0);
}

/* Use list zero with the caller's preview check and direction source. */
void army_org_update_primary_selection(u8 check_action, u8 input_mode)
{
    army_org_update_list_selection(0, check_action, input_mode);
}

#define CAM_WS ((CameraWorkspace *)g_army_org_workspace)

/*
 * Update lists[list_index] and resolve both active lists. A nonzero check_action polls the
 * preview handler before applying a direction. Input mode 0 reads menu directions, 1 reads
 * alternate directions and other values skip directional input. Only list zero supplies the
 * shared selection position.
 */
void army_org_update_list_selection(s32 list_index, u8 check_action, u8 input_mode)
{
    ArmyOrgSelectionCursor *list;
    u8 list_number = (u8)list_index;
    u8 action_enabled = check_action;
    u8 mode = input_mode;
    s32 direction;
    s32 previous_page, previous_cursor;
    s32 previous_mode;
    u16 previous_formation_slot, previous_legion_slot;
    u8 action;
    u8 changed;
    s32 index;

    action = 0;
    if (mode == 1) {
        direction = army_org_read_alternate_direction();
    } else {
        direction = -1;
        if (!mode) {
            direction = army_org_read_menu_direction();
        }
    }
    list = &CAM_WS->lists[list_number];
    previous_mode = list->mode;
    previous_page = list->page;
    previous_cursor = list->cursor;
    previous_formation_slot = CAM_WS->formation_slot;
    previous_legion_slot = CAM_WS->legion_slot;
    CAM_WS->previous_member = (u16)CAM_WS->member;
    /* An action can change the mode without changing the cursor. Save the old view. */
    if (action_enabled) {
        action = army_org_handle_roster_preview_input();
        if (action) {
            list->previous_mode = previous_mode;
            list->previous_cursor = previous_cursor;
            list->previous_page = previous_page;
        }
    }
    /* Either high bit suppresses the direction step even when a direction was read. */
    if (!(D_800E8100 & 0xC000)) {
        if (direction >= 0) {
            func_000B0BFC(list_number, direction);
        }
    }
    if (list_number == 0) {
        CAM_WS->selection = list->cursor;
    }
    /* Alternate input keeps the shared page for list one and on pages 0, 1 and 6. */
    if (mode == 1) {
        if (list_number || CAM_WS->page <= 1) {
            goto refresh_selection;
        }
        if (CAM_WS->page == 6) {
            goto refresh_selection;
        }
    }
    CAM_WS->page = list->page;
refresh_selection:
    army_org_resolve_list_selections();
    /* An open detail view needs the old member as well as the newly resolved ID. */
    if (CAM_WS->previous_member != (u16)CAM_WS->member && CAM_WS->detail_open) {
        CAM_WS->field_1A6 = CAM_WS->previous_member;
        func_000c6fe8((u16)CAM_WS->member);
    }
    changed = 0;
    if (previous_formation_slot != CAM_WS->formation_slot) {
        CAM_WS->previous_formation_slot = previous_formation_slot;
        changed++;
    }
    if (previous_legion_slot != CAM_WS->legion_slot) {
        changed++;
        CAM_WS->previous_legion_slot = previous_legion_slot;
        list->previous_cursor = previous_cursor;
        list->previous_page = previous_page;
        list->previous_mode = previous_mode;
    }
    if (list->cursor != previous_cursor || ((previous_page != list->page) | (changed != 0))) {
        /* Consume bit 0x800 in place of playing the next movement sound. */
        if (CAM_WS->flags_A4 & 0x800) {
            CAM_WS->flags_A4 &= ~0x800;
        } else {
            army_org_play_sound_effect(0x2E2);
        }
    }
    /* Alternate input stops after selection, history and sound updates. */
    if (mode == 1) {
        return;
    }
    /* Only list zero starts motion here. Byte +0x609 selects the shorter duration at 2. */
    for (index = 0; index < 1; index++) {
        list = &CAM_WS->lists[index];
        if (list->cursor != (u16)previous_cursor || list->page != (u16)previous_page) {
            list->previous_cursor = previous_cursor;
            list->previous_page = previous_page;
            list->previous_mode = previous_mode;
            list->duration = CAM_WS->reserved_609 == 2 ? 0x70 : 0x80;
            list->active_step = 1;
            if (CAM_WS->detail_open == 1) {
                CAM_WS->reserved_609 = 0;
            }
        }
    }
    if (!CAM_WS->detail_open) {
        if (CAM_WS->lists[list_number].page != previous_page) {
            if (army_org_find_window(0) && !CAM_WS->detail_open) {
                list = &CAM_WS->lists[list_number];
                if (!army_org_find_window(2)) {
                    /* Mode 2 skips refresh for the 3 and 4 pair tested against field_04. */
                    if (((list->field_04 == 3 && list->previous_page == 4) ||
                         (list->field_04 == 4 && list->previous_page == 3)) && list->mode == 2) {
                        return;
                    }
                    army_org_refresh_selection_panel();
                }
            }
        } else if (action) {
            army_org_refresh_selection_panel();
        }
    }
}

/*
 * Translate each active cursor into workspace IDs in list order. Pages 0 and 1 leave IDs
 * intact. A later list can overwrite an ID set by the first.
 */
void army_org_resolve_list_selections(void)
{
    s32 list_index;

    for (list_index = 0; list_index < 2; list_index++) {
        ArmyOrgListWorkspace *state = (ArmyOrgListWorkspace *)g_army_org_workspace;
        ArmyOrgSelectionCursor *list = &state->selection.lists[list_index];
        if (list->active) {
            switch (list->page) {
            case 0:
            case 1:
                break;
            case 2:
                /* The upper clamp assumes a nonempty member index list. */
                if (list->cursor >= state->army.free_members) {
                    list->cursor = state->army.free_members - 1;
                }
                list->member_cursor = list->cursor;
                state->selection.member = state->selection.member_indices[list->cursor];
                break;
            case 3:
                list->squad_cursor = list->cursor;
                state->selection.squad = state->selection.squad_indices[list->cursor];
                /* Mode 1 selects a member by formation cell within the resolved squad. */
                if (list->mode == 1) {
                    state->selection.member = state->army.squads[state->selection.squad]
                        .members[state->selection.formation_slot];
                }
                break;
            case 4:
                list->legion_cursor = list->cursor;
                state->selection.legion = state->selection.legion_indices[list->cursor];
                if (list->mode != 1) {
                    if (list->mode == 2) {
                        s32 squad = state->army.legions[state->selection.legion]
                            .squads[state->selection.legion_slot];
                        if (squad == ARMY_ORG_EMPTY_SLOT) {
                            /*
                             * Encode an empty column as 0x80 plus its linear position
                             * across five columns per legion. This value cannot index the
                             * squad array.
                             */
                            state->selection.squad = 0x80
                                + state->selection.legion * ARMY_ORG_LEGION_SQUAD_SLOTS
                                + state->selection.legion_slot;
                        } else {
                            state->selection.squad = squad;
                        }
                    }
                } else {
                    /* Mode 1 writes only the member here. An empty column supplies 0xFF. */
                    s32 squad = state->army.legions[state->selection.legion]
                            .squads[state->selection.legion_slot];
                    if (squad == ARMY_ORG_EMPTY_SLOT) {
                        state->selection.member = squad;
                    } else {
                        state->selection.member = state->army.squads[squad]
                            .members[state->selection.formation_slot];
                    }
                }
                break;
            }
        }
    }
}

/* Return 0 through 3 for the first set mask from 0x800 down to 0x100, or -1. */
s32 army_org_read_menu_direction(void)
{
    u16 b = D_800E8700;
    s32 r = -1;
    if (b & 0x800) {
        r = 0;
    } else if (b & 0x400) {
        r = 1;
    } else if (b & 0x200) {
        r = 2;
    } else if (b & 0x100) {
        r = 3;
    }
    return r;
}

/* === Camera tracking and cursor placement === */

/* For a negative grid index, return its wrapped column in the range 0 through 5. */
static inline s32 negative_grid_column(s32 index)
{
    s32 quotient = index / 6;
    s32 rem = index - quotient * 6;

    if (rem != 0) {
        return 6 - __builtin_abs(rem);
    }
    return 0;
}

/*
 * Track the primary page or four column focus, advance the camera and place the cursor
 * relative to the new camera position. The first visible index is stored as a halfword but
 * can project into negative rows.
 */
void army_org_update_roster_camera_and_cursor(void)
{
    float target_x;
    float target_y;
    float cursor_x;
    float cursor_y;
    u8 moved;
    u8 layout;
    s32 grid_idx;
    const float *offset;
    ArmyOrgSelectionCursor *cursor;
    s32 sel_col;
    s32 first;
    s32 first_col;
    s32 page_span;
    s32 selection;

    moved = 0;
    layout = CAM_WS->layout;
    /*
     * Each layout has a row count and visible width in D_801EF160 and an X,Y offset in
     * D_801EF194.
     */
    grid_idx = layout * 2;
    offset = D_801EF194[layout];
    cursor = &CAM_WS->lists[0];

    /* Either flag overrides page tracking. Bit 0x100 also subtracts 40 from target Y. */
    if (CAM_WS->flags & 0x300) {
        army_org_project_four_column_focus(&target_x, &target_y, CAM_WS->focus_index);
        target_x = target_x + 24.0f + 8.0f;
        target_y = target_y + 32.0f + 4.0f;
        if (CAM_WS->flags & 0x100) {
            target_y -= 40.0f;
        }
        moved++;
    } else if (CAM_WS->lists[0].active != 0) {
        switch (CAM_WS->lists[0].page) {
        case 0:
        case 1:
        {
            s16 first = (s16)CAM_WS->first;
            /*
             * Discard the signed remainder to put the view anchor on a six slot boundary.
             */
            if ((s16)(first % 6) != 0) {
                CAM_WS->first = (s16)(first / 6) * 6;
            }
            army_org_project_roster_view_anchor(&target_x, &target_y);
            target_x = CAM_WS->base_x + target_x - offset[0];
            target_y = CAM_WS->base_y + target_y - offset[1];
            moved++;
            break;
        }
        case 2:
        {
            CameraWorkspace *ws = CAM_WS;
            selection = ws->selection;
            /*
             * Detail follows the entry with a (24, 84) offset instead of scrolling the
             * grid.
             */
            if (ws->detail_open != 0) {
                army_org_project_member_list_entry(&target_x, &target_y, selection);
                target_x = CAM_WS->base_x + target_x + 24.0f;
                target_y = CAM_WS->base_y + target_y + 80.0f + 4.0f;
                moved++;
            } else {
                sel_col = selection % 6;
                sel_col = sel_col < 0 ? sel_col + 6 : sel_col;
                first = (s16)ws->first;
                first_col = first % 6;
                first_col = first_col < 0 ? first_col + 6 : first_col;
                /*
                 * The last visible index is inclusive. Each row spans six grid positions.
                 */
                page_span = D_801EF160[grid_idx] * 6 - 1;

                if (sel_col < first_col) {
                    first -= 1;
                } else if (first_col + D_801EF160[grid_idx + 1] - 1 < sel_col) {
                    first += 1;
                }

                /*
                 * Move one row at a time except for the twelve slot retreat when first is
                 * below six.
                 */
                if (first + page_span < selection) {
                    first += 6;
                } else if (selection < first) {
                    first = first >= 6 ? first - 6 : first - 12;
                } else if (((cursor->active & 0xC) == 0) & (selection < 6)) {
                    if (first + 5 < selection) {
                        first += 6;
                    }
                }

                CAM_WS->first = first;
                army_org_project_roster_grid_slot(&target_x, &target_y, (s16)first);
                target_x -= offset[0];
                target_y -= offset[1];
                moved++;
            }
            break;
        }
        case 3:
        {
            CameraWorkspace *ws;
            u8 open;

            do {
                ws = CAM_WS;
                open = ws->detail_open;
            } while (0);
            if (open != 0) {
                /*
                 * Both formation detail pages offset the selected cell by (12, 114) plus
                 * the base.
                 */
                func_000b3704(&target_x, &target_y, ws->selection);
                target_x = CAM_WS->base_x + target_x + 8.0f + 4.0f;
                target_y = CAM_WS->base_y + target_y + 110.0f + 4.0f;
                moved++;
            } else {
                s32 group_count, col_offset;
                u16 sel;

                /*
                 * Reverse the groups of three squads. Each group uses twelve grid slots and
                 * each squad in the group advances two columns.
                 */
                group_count = (ws->independent_squads - 1) / 3;
                sel = ws->selection;
                selection = (group_count - (u16)(sel / 3u)) * 3;
                col_offset = (u16)(sel % 3u) * 2 - 12;
                selection = col_offset - (selection / 3) * 12;
                sel_col = selection % 6;
                sel_col = sel_col < 0 ? sel_col + 6 : sel_col;
                first = (s16)ws->first;
                /* The unsigned test catches first values from -6 through -1. */
                first = ((u32)(first + 6) < 6u) ? (first - 6) : first;
                if (first >= 0) {
                    first %= 6;
                    first -= 12;
                } else if (selection / 3 != group_count && ((__builtin_abs(first + 1) / 6) & 1) == 0) {
                    first -= 6;
                } else if (first >= -6 && first < 0) {
                    first -= 6;
                }
                /*
                 * Align to an even slot before moving by two across or twelve between
                 * groups.
                 */
                first -= first & 1;
                first_col = first % 6;
                first_col = first_col < 0 ? first_col + 6 : first_col;
                page_span = D_801EF160[grid_idx] * 6 - 1;

                if (sel_col < first_col) {
                    first -= 2;
                } else if (first_col + D_801EF160[grid_idx + 1] - 1 < sel_col) {
                    first += 2;
                }

                if (first + page_span < selection) {
                    first += 12;
                } else if (selection / 6 < first / 6) {
                    first -= 12;
                }

                CAM_WS->first = first;
                army_org_project_roster_grid_slot(&target_x, &target_y, (s16)first);
                target_x -= offset[0];
                target_y -= offset[1];
                moved++;
            }
            break;
        }
        case 4:
        {
            CameraWorkspace *ws = CAM_WS;
            if (ws->detail_open != 0) {
                army_org_project_roster_legion_member(&target_x, &target_y, cursor->cursor, ws->legion_slot);
                target_x = CAM_WS->base_x + target_x + 8.0f + 4.0f;
                target_y = CAM_WS->base_y + target_y + 110.0f + 4.0f;
                moved++;
            } else {
                s32 rows = (ws->independent_squads + 2) / 3;
                s32 neg_rows;
                s32 step;
                float *px, *py;
                s32 row;

                first = (s16)ws->first;
                /*
                 * Reserve twelve slots per group of up to three squads. Legions run in
                 * reverse selection order at a stride of 24 with a two slot bias.
                 */
                neg_rows = -(rows * 12);
                step = (ws->legion_count - ws->selection) * 24 - 2;
                selection = neg_rows - step;

                /* Keep the output pair together and sign-extend the row in two steps for KMC. */
                /* Mode zero anchors the entire legion directly at the computed position. */
                if (cursor->mode == 0) {
                    do {
                        px = &target_x;
                        py = &target_y;
                    } while (0);
                    row = (u32)selection << 16;
                    row >>= 16;
                    ws->first = selection;
                } else {
                    /*
                     * Slot tracking adds the column displacement and uses a fixed four
                     * column band.
                     */
                    selection = selection + D_801EF188[ws->legion_slot];
                    sel_col = negative_grid_column(selection);
                    first_col = first < 0 ? negative_grid_column(first) : first % 6;
                    page_span = D_801EF160[grid_idx] * 6 - 1;

                    if (sel_col < first_col) {
                        first -= first & 1;
                        first -= 2;
                    } else if (first_col + 3 < sel_col) {
                        first -= first & 1;
                        first += 2;
                    }

                    if (first + page_span < selection) {
                        if (first >= 6) {
                            first %= 6;
                        }
                        first += 12;
                    } else if (selection / 6 < first / 6) {
                        if (first >= 6) {
                            first %= 6;
                        }
                        first -= 12;
                    }

                    do {
                        px = &target_x;
                        py = &target_y;
                    } while (0);
                    CAM_WS->first = first;
                    row = (u32)first << 16;
                    row >>= 16;
                }
                army_org_project_roster_grid_slot(px, py, row);
                target_x -= offset[0];
                target_y -= offset[1];
                /* This boundary keeps the two projection paths separate in the late jump pass. */
                do {
                    moved++;
                } while (0);
            }
            break;
        }
        }
    }

    {
        CameraWorkspace *ws = CAM_WS;
        u8 reset = ws->reset_lerp;
        u8 steps;
        /*
         * Reset cancels interpolation. Otherwise divide the remaining distance by the steps
         * left, starting at four, so a moving target can change the step.
         */
        if (reset != 0) {
            moved++;
        }
        steps = ws->lerp_steps;
        if (steps == 0) {
            if (moved != 0) {
                if (reset != 0) {
                    ws->lerp_steps = 0;
                } else {
                    float denom;
                    ws->lerp_steps = 4;
                    ws = CAM_WS;
                    denom = (float)ws->lerp_steps;
                    ws->step_x = (target_x - ws->cur_x) / denom;
                    ws->step_y = (target_y - ws->cur_y) / denom;
                    ws->lerp_steps--;
                }
            }
        } else if (reset != 0) {
            ws->lerp_steps = 0;
        } else {
            float denom;
            moved++;
            denom = (float)steps;
            ws->step_x = (target_x - ws->cur_x) / denom;
            ws->step_y = (target_y - ws->cur_y) / denom;
            ws->lerp_steps--;
        }
    }

    CAM_WS->reset_lerp = 0;
    if (moved != 0) {
        /* Snap on reset or the last step to avoid residual rounding error. */
        if (CAM_WS->lerp_steps == 0) {
            CAM_WS->cur_x = target_x;
            CAM_WS->cur_y = target_y;
        } else {
            CAM_WS->cur_x += CAM_WS->step_x;
            CAM_WS->cur_y += CAM_WS->step_y;
        }
    }

    /*
     * Start the cursor anchor at the target, then apply the page or focus projection
     * independently of camera interpolation.
     */
    cursor_x = target_x;
    cursor_y = target_y;
    if (CAM_WS->flags & 0x300) {
        army_org_project_four_column_focus(&cursor_x, &cursor_y, CAM_WS->focus_index);
        cursor_x += 32.0f;
        cursor_y += 32.0f;
    } else {
        switch (cursor->page) {
        case 0:
            CAM_WS->indicator_flag = 0;
            army_org_project_roster_view_anchor(&cursor_x, &cursor_y);
            cursor_x += 32.0f;
            cursor_y += -40.0f;
            break;
        case 1:
            CAM_WS->indicator_flag = 0;
            army_org_project_roster_view_anchor(&cursor_x, &cursor_y);
            cursor_x += -4.0f;
            cursor_y += -30.0f;
            break;
        case 2:
            /*
             * The member indicator uses bit 0x80. Cell views also set it for empty cells.
             */
            CAM_WS->indicator_flag = (CAM_WS->members[CAM_WS->member].flags >> 7);
            army_org_project_member_list_entry(&cursor_x, &cursor_y, CAM_WS->selection);
            cursor_x += 32.0f;
            cursor_y += 32.0f;
            break;
        case 3:
            if (cursor->mode == 1) {
                if (CAM_WS->member == 0xFF || (CAM_WS->members[CAM_WS->member].flags & 0x80)) {
                    CAM_WS->indicator_flag = 1;
                } else {
                    CAM_WS->indicator_flag = 0;
                }
                func_000b3704(&cursor_x, &cursor_y, CAM_WS->selection);
                cursor_x += 20.0f;
                cursor_y += 64.0f;
            } else {
                army_org_project_independent_squad(&cursor_x, &cursor_y, CAM_WS->selection);
            }
            break;
        case 4:
            if (CAM_WS->detail_open != 0) {
                if (CAM_WS->member == 0xFF || (CAM_WS->members[CAM_WS->member].flags & 0x80)) {
                    CAM_WS->indicator_flag = 1;
                } else {
                    CAM_WS->indicator_flag = 0;
                }
                army_org_project_roster_legion_member(&cursor_x, &cursor_y, cursor->cursor, CAM_WS->legion_slot);
                cursor_x += 20.0f;
                cursor_y += 64.0f;
            } else if (cursor->mode == 1) {
                if (CAM_WS->member == 0xFF || (CAM_WS->members[CAM_WS->member].flags & 0x80)) {
                    CAM_WS->indicator_flag = 1;
                } else {
                    CAM_WS->indicator_flag = 0;
                }
                army_org_project_roster_legion_member(&cursor_x, &cursor_y, cursor->cursor, CAM_WS->legion_slot);
                cursor_x += 20.0f;
                cursor_y += 64.0f;
            }
            break;
        }
    }

    /* Center at (160, 120), then truncate both coordinates before adding cursor bob. */
    cursor_x = CAM_WS->cur_x + 160.0f - cursor_x;
    cursor_y = CAM_WS->cur_y + 120.0f - cursor_y;
    army_org_update_cursor_bob((s32)cursor_x, (s32)cursor_y, 0);
}

/* Return 0 through 3 for the first alternate mask in order 8, 4, 2, 1, or -1. */
s32 army_org_read_alternate_direction(void)
{
    u16 buttons = D_800E79BC;
    s32 direction = -1;
    if (buttons & 8) {
        direction = 0;
    } else if (buttons & 4) {
        direction = 1;
    } else if (buttons & 2) {
        direction = 2;
    } else if (buttons & 1) {
        direction = 3;
    }
    return direction;
}

/* === Formation masks and occupancy === */

/*
 * Rebuild the fifteen draw masks for squad_index in ascending cell order. Unpacking a size
 * 2 character sets kind 3. These masks affect drawing without changing the nine member IDs
 * or testing whether a placement is legal.
 */
void army_org_rebuild_formation_draw_masks(s32 squad_index)
{
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    s32 i;
    /* Start the nine cells with all four bits set and the six extra masks clear. */
    for (i = 0; i < 15; i++) {
        squad->reserved_0E[i] = (i < ARMY_ORG_SQUAD_FORMATION_SLOTS) ? 0xF : 0;
    }
    for (i = 0; i < ARMY_ORG_SQUAD_FORMATION_SLOTS; i++) {
        u8 member = squad->members[i];
        if (member != ARMY_ORG_EMPTY_SLOT && ARMY_ORG_WORKSPACE->members[member].kind == 3) {
            squad->reserved_0E[i] = 0xF;
            /*
             * Only the first two rows have extra masks at i + 9. Extend to adjacent columns
             * without wrapping across a row edge.
             */
            if (i < 6) {
                squad->reserved_0E[i + 9] |= 3;
                switch (i % 3) {
                case 0:
                    squad->reserved_0E[i + 10] |= 1;
                    squad->reserved_0E[i + 1] |= 5;
                    break;
                case 1:
                    squad->reserved_0E[i + 10] |= 1;
                    squad->reserved_0E[i + 8] |= 2;
                    squad->reserved_0E[i - 1] |= 0xA;
                    squad->reserved_0E[i + 1] |= 5;
                    break;
                case 2:
                    squad->reserved_0E[i + 8] |= 2;
                    squad->reserved_0E[i - 1] |= 0xA;
                    break;
                }
            }
            /*
             * In the preceding row keep bits 0 and 1 directly above the cell. Clear 0x04 on
             * the right diagonal and 0x08 on the left where present.
             */
            if (i >= 3) {
                squad->reserved_0E[i - 3] &= 3;
                switch (i % 3) {
                case 0:
                    squad->reserved_0E[i - 2] &= 0xB;
                    break;
                case 1:
                    squad->reserved_0E[i - 2] &= 0xB;
                    squad->reserved_0E[i - 4] &= 7;
                    break;
                case 2:
                    squad->reserved_0E[i - 4] &= 7;
                    break;
                }
            }
        }
    }
}

/* Clear byte +0x98 of the state reached through 0x80196AF8. */
void func_000b3438(void)
{
    CameraWorkspace *state = *(CameraWorkspace **)0x80196AF8;
    state->reserved_098 = 0;
}

/*
 * Return the number of nonempty cells in squad. A soldier group or large member counts once
 * here. army_org_get_squad_slot_cost applies the separate size rule.
 */
s32 army_org_count_occupied_formation_slots(u16 squad)
{
    s32 slot = 0;
    s32 count = 0;
    ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
    u8 *row = (u8 *)workspace + squad * sizeof(workspace->squads[0]);

    do {
        /* The byte offset advances members[0] by one cell per iteration. */
        count += ((ArmyOrgWorkspace *)(row + slot))->squads[0].members[0] != ARMY_ORG_EMPTY_SLOT;
        slot++;
    } while (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS);
    return count;
}

/* Store the five roster draw passes in argument order at +0x92 through +0x96. */
void army_org_set_roster_draw_order(signed char field_92, signed char field_93, signed char field_94,
                   signed char field_95, unsigned char field_96)
{
    CameraWorkspace *state = *(CameraWorkspace **)0x80196AF8;

    state->field_92 = field_92;
    state->field_93 = field_93;
    state->field_94 = field_94;
    state->field_95 = field_95;
    state->field_96 = field_96;
}

/* Project index in reversed groups of six and subtract 72 from the entry Y coordinate. */
void army_org_project_member_list_entry(float *outX, float *outY, int index)
{
    float row = (float)(index / 6);
    float col = (float)(5 - (index % 6));

    *outX = (10.0f - (row * 36.0f)) + (col * 15.0f) + 0.5f;
    *outY = ((col * 25.0f) + -5.0f + (row * 10.0f) + 0.5f) - 72.0f;
}

/* Write the four column entry coordinates with a half pixel bias on both axes. */
void army_org_project_four_column_list_entry(float *x, float *y, s32 index)
{
    s32 slot = index;
    float column = index / 4;
    float scale = 10.0f;
    float row = 3 - (slot % 4);

    *x = scale - column * 36.0f + row * 15.0f + 0.5f;
    /* Repeating the signed division keeps slot live across the X store in KMC. */
    *y = row * 25.0f + -5.0f + (slot / 4) * scale + 0.5f;
}

/* Project independent squad n in reversed groups of three with one extra column. */
void army_org_project_independent_squad(f32 *x, f32 *y, s32 n)
{
    s32 col = (ARMY_ORG_WORKSPACE->independent_squads - 1) / 3 - n / 3 + 1;
    s32 row = 2 - n % 3;
    f32 c = col;
    f32 r = row;
    *x = c * 72.0f + r * 30.0f + 0.5f;
    *y = r * 50.0f - c * 20.0f + 0.5f - 72.0f;
}

/* Project squad i, then subtract the selected cell origin and add another half pixel. */
static void func_000b3704(f32 *x, f32 *y, s32 i)
{
    s32 c = (ARMY_ORG_WORKSPACE->independent_squads - 1) / 3 - i / 3 + 1;
    s32 r = 2 - i % 3;
    f32 col = c;
    f32 row = r;
    CellOrigin *origin = &D_801EE38C[*(u16 *)(g_army_org_workspace + 0x19A)];
    *x = col * 72.0f + row * 30.0f + 0.5f;
    *y = row * 50.0f - col * 20.0f + 0.5f - 72.0f;
    *x = *x - origin->x + 0.5f;
    *y = *y - origin->y + 0.5f;
}
