/*
 * Army organization roster projections, cursor offsets and panel rectangles.
 *
 * ListState reads the layout at +0x97 and the primary cursor at +0x134. The selection at
 * +0x184 is a list position. The first visible position at +0x186 can be negative when
 * viewed as s16. CursorOffset records start at +0x10A4. ArmyOrgSelection supplies the
 * formation cell at +0x19A.
 *
 * For layout changes, keep the roster and local projections paired. D_801EFAFC maps five
 * legion slots to display positions and D_801EE38C supplies cell origins. Changing those
 * coordinates leaves the squad IDs and formation rules intact. Check camera scrolling in
 * army_org_selection_camera.c when changing the grid stride.
 */

#include "common/types.h"
#include "game/army_org.h"
#include "game/army_org_legion_projection.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_six_column_projection.h"

typedef float f32;

typedef struct {
    s32 frame;
    s32 field_04;
    s32 x, y;
} CursorOffset;

typedef struct {
    u8 reserved_000[0x97];
    u8 layout;
    u8 reserved_098[0x12C - 0x98];
    u16 field_12C;
    u8 reserved_12E[0x134 - 0x12E];
    ArmyOrgSelectionCursor lists[2];
    u8 reserved_174[0x182 - 0x174];
    u16 mode;
    u16 selection;
    u16 first;
    u8 reserved_188[0x60A - 0x188];
    u8 reset;
    u8 reserved_60B[0x10A4 - 0x60B];
    CursorOffset offsets[8];
} ListState;

#define LIST ((ListState *)g_army_org_workspace)
#define SELECTION ((ArmyOrgSelection *)g_army_org_workspace)

typedef struct {
    s16 x, y;
} CellOrigin;

const u8 data_000dc3e8[] = {
    0, 0, 0, 2,
    0, 0, 0, 1,
    0, 0, 0, 4,
    0, 0, 0, 3,
};

extern CellOrigin D_801EE38C[];
extern s32 D_801EF160[];
extern const s16 D_801EF1BC[];

/* === Legion coordinates on the roster === */

/*
 * Write the roster coordinates of slot_index in legion_index. Each legion spans six
 * projected positions after the independent squads. The last legion in the list projects
 * first.
 */
void army_org_project_roster_legion_slot(float *x, float *y, s32 legion_index, s32 slot_index)
{
    LegionSlotOrder order = D_801EFAFC;
    s32 count = ARMY_ORG_WORKSPACE->independent_squads;
    /* Round the squad count up to a group of three, then add one roster column. */
    s32 start = count ? ((count + 2) / 3) * 3 + 3 : 3;
    s32 legion = ARMY_ORG_WORKSPACE->legion_count - legion_index - 1;
    s32 slot;
    s32 position;

    if (legion < 0) {
        legion = 0;
    }
    /* Use the mapped position for all offsets, including the special case at zero. */
    slot = order.position[slot_index];
    if (slot == 0) {
        /*
         * Position two plus half a column vector (36, -10) centers this slot between
         * columns.
         */
        position = start + legion * 6 + 2;
        {
            float column = position / 3;
            float row = position % 3;
            float column_x, row_x, row_y, column_y;
            column_x = column * 72.0f;
            row_x = row * 30.0f;
            row_y = row * 50.0f;
            column_y = column * 20.0f;
            *x = column_x + 36.0f + row_x + 0.5f;
            *y = row_y - column_y - 10.0f + 0.5f - 72.0f;
        }
    } else {
        s32 base_position;
        s32 adjusted;
        /*
         * Positions 1 and 2 start one slot earlier. Odd and even values then shift in
         * opposite directions.
         */
        base_position = start + legion * 6;
        if (slot < 3) {
            base_position--;
        }
        adjusted = (slot & 1) ? base_position + 1 : base_position - 1;
        position = adjusted + slot;
        {
            float column = position / 3;
            float row = position % 3;
            float column_x, row_x, row_y, column_y;
            column_x = column * 72.0f;
            row_x = row * 30.0f;
            row_y = row * 50.0f;
            column_y = column * 20.0f;
            *x = column_x + row_x + 0.5f;
            *y = row_y - column_y + 0.5f - 72.0f;
        }
    }
}

/* Subtract the selected formation cell origin from the projected roster slot. */
void army_org_project_roster_legion_member(f32 *x, f32 *y, s32 legion_index, s32 slot_index) {
    CellOrigin *origin;
    army_org_project_roster_legion_slot(x, y, legion_index, slot_index);
    origin = &D_801EE38C[SELECTION->formation_slot];
    *x -= origin->x;
    *y -= origin->y;
}

/* === View origin and grid coordinates === */

/* Wrap a negative index to column 0 through 5, keeping multiples of six at zero. */
static inline s32 negative_grid_column(s32 index)
{
    s32 remainder = index - (index / 6) * 6;
    if (remainder) {
        return 6 - __builtin_abs(remainder);
    }
    return 0;
}

/*
 * Align the view origin to the primary selection on reset or when the selection leaves the
 * visible band. Visibility uses four columns and a layout dependent number of six slot
 * rows. Legion mode zero always realigns.
 */
void army_org_realign_roster_view_origin(void)
{
    s32 first;
    s32 first_column;
    s32 last_offset;
    s32 selected;
    s32 column;
    u16 source;
    ListState *state;
    ArmyOrgSelectionCursor *list;
    s32 rows;

    state = LIST;
    /* Use the first value of the layout pair. The final visible offset is inclusive. */
    rows = D_801EF160[state->layout * 2];
    last_offset = rows * 6 - 1;
    source = state->first;
    first = (s16)source;
    list = &state->lists[0];
    first_column = first < 0 ? negative_grid_column(first) : first % 6;

    switch (list->page) {
    case 0:
    case 1:
    case 2:
        /* Pages 0 through 2 use the unsigned list position directly. */
        source = LIST->selection;
        selected = (u16)source;
        column = selected < 0 ? negative_grid_column(selected) : selected % 6;
        if (((LIST->reset != 0) | (selected < 0)) || column < first_column ||
            first_column + 3 < column || ((first + last_offset < selected) | (selected < first))) {
            first = selected;
        }
        break;
    case 3:
        source = LIST->selection;
        /*
         * Squad groups run backward in steps of twelve. The three entries in each group
         * start at offsets 0, 2 and 4 from its base.
         */
        selected = ((ARMY_ORG_WORKSPACE->independent_squads - 1) / 3 - (u16)(source / 3u)) * 3;
        column = (u16)(source % 3u) * 2 - 12;
        selected = column - (selected / 3) * 12;
        column = negative_grid_column(selected);
        /* The lower bound compares signed row quotients, which truncate toward zero. */
        if (((LIST->reset != 0) | (column < first_column)) || first_column + 3 < column ||
            (s16)LIST->first + last_offset < selected || selected / 6 < (s16)LIST->first / 6) {
            first = selected;
        }
        break;
    case 4: {
        /*
         * Skip the squad groups, then use -24 times (selection + 1) plus 2. The continuous
         * camera uses legion_count minus selection for its own target.
         */
        s32 q = (ARMY_ORG_WORKSPACE->independent_squads + 2) / 3;
        u32 span = q * 12;
        u32 base = 0u - span;
        s32 cursor = (s32)LIST->selection + 1;
        u32 step = cursor * 24;
        step -= 2;
        selected = (s32)base - (s32)step;
        column = negative_grid_column(selected);
        if (list->mode == 0) {
            first = selected;
        } else if (((LIST->reset != 0) | (column < first_column)) ||
                   first_column + 3 < column || first + last_offset < selected ||
                   selected / 6 < first / 6) {
            first = selected;
        }
        break;
    }
    }

    LIST->first = first;
}

/* Project a signed six column grid position, including rows before zero. */
void army_org_project_roster_grid_slot(float *x, float *y, s32 index)
{
    army_org_project_six_column_slot(x, y, index);
}

/* Offset the first visible slot by one (15, 25) grid step to anchor the view. */
void army_org_project_roster_view_anchor(float *x, float *y)
{
    s32 index = (s16)LIST->first;
    army_org_project_six_column_slot(x, y, index);
    *x += 15.0f;
    *y += 25.0f;
}

/* Write the focus point for index with the four positions in each group reversed. */
void army_org_project_four_column_focus(float *x, float *y, s32 index)
{
    s32 slot = index;
    float column = index / 4;
    float scale = 10.0f;
    float row = 3 - (slot % 4);

    *x = scale - column * 36.0f + row * 15.0f + 0.5f;
    /* Repeating the signed division keeps slot live across the X store in KMC. */
    *y = row * 25.0f + -5.0f + (slot / 4) * scale + 0.5f;
}

/* === Local formation coordinates === */

/* Project independent squad index in groups of three and subtract its cell origin. */
void army_org_project_squad_member_local(f32 *x, f32 *y, s32 index) {
    CellOrigin *origin = &D_801EE38C[SELECTION->formation_slot];
    s32 column_index = (ARMY_ORG_WORKSPACE->independent_squads - 1) / 3 - index / 3;
    s32 row_index = 2 - index % 3;
    f32 column = column_index;
    f32 row = row_index;
    *x = column * 72.0f + row * 30.0f - origin->x + 0.5f;
    *y = row * 50.0f - column * 20.0f - origin->y + 0.5f;
}

/* Resolve the local legion slot and subtract the current formation cell origin. */
void army_org_project_legion_member_local(f32 *x, f32 *y, s32 legion_index, s32 slot_index) {
    CellOrigin *origin;
    army_org_project_legion_slot_local(x, y, legion_index, slot_index);
    origin = &D_801EE38C[SELECTION->formation_slot];
    *x -= origin->x;
    *y -= origin->y;
}

/*
 * Write local coordinates for the same slot permutation as
 * army_org_project_roster_legion_slot. Omit its extra starting column and final subtraction
 * of 72 from Y.
 */
void army_org_project_legion_slot_local(float *x, float *y, s32 legion_index, s32 slot_index)
{
    LegionSlotOrder order = D_801EFAFC;
    s32 count = ARMY_ORG_WORKSPACE->independent_squads;
    s32 start = count ? ((count + 2) / 3) * 3 : 0;
    s32 legion = ARMY_ORG_WORKSPACE->legion_count - legion_index - 1;
    s32 slot;
    s32 position;

    if (legion < 0) {
        legion = 0;
    }
    /* The slot table is indexed by legion column, independently of formation_slot. */
    slot = order.position[slot_index];
    if (slot == 0) {
        position = start + legion * 6 + 2;
        {
            float column = position / 3;
            float row = position % 3;
            float column_x, row_x, row_y, column_y;
            column_x = column * 72.0f;
            row_x = row * 30.0f;
            row_y = row * 50.0f;
            column_y = column * 20.0f;
            *x = column_x + 36.0f + row_x + 0.5f;
            *y = row_y - column_y - 10.0f + 0.5f;
        }
    } else {
        s32 base_position;
        s32 adjusted;
        base_position = start + legion * 6;
        if (slot < 3) {
            base_position--;
        }
        adjusted = (slot & 1) ? base_position + 1 : base_position - 1;
        position = adjusted + slot;
        {
            float column = position / 3;
            float row = position % 3;
            float column_x, row_x, row_y, column_y;
            column_x = column * 72.0f;
            row_x = row * 30.0f;
            row_y = row * 50.0f;
            column_y = column * 20.0f;
            *x = column_x + row_x + 0.5f;
            *y = row_y - column_y + 0.5f;
        }
    }
}

/* === Cursor offsets and panel bounds === */

/* Advance the frame for cursor index and store (x, y plus the table offset). */
void army_org_update_cursor_bob(s32 x, s32 y, s32 index) {
    CursorOffset *offset = &LIST->offsets[index];
    s32 frame = offset->frame++;
    /* Keep both loads after their frame stores under KMC. */
    s32 y_offset = ((s16 *)D_801EF1BC)[frame];
    /* At marker 99 use entry 1 immediately and resume at entry 2 on the next call. */
    if (y_offset == 99) {
        offset->frame = 2;
        y_offset = ((s16 *)D_801EF1BC)[1];
    }
    offset->x = x;
    offset->y = y + y_offset;
}

/* Place cursor zero using the shared counter modulo ten instead of its own frame. */
void army_org_set_cursor_position_by_phase(s32 x, s32 y) {
    ListState *state = LIST;
    s32 y_offset = D_801EF1BC[1 + state->field_12C % 10];
    state->offsets[0].x = x;
    state->offsets[0].y = y + y_offset;
}

/*
 * Write left, top, right and bottom edges for the selection panel. The width and height
 * pointers receive absolute edges. Unhandled modes leave all outputs untouched.
 */
void army_org_get_selection_panel_bounds(s16 *x, s16 *y, s16 *width, s16 *height) {
    s32 mode = LIST->mode;
    u8 submode;
    /* A member submode uses mode 2 bounds. A legion squad selection uses mode 3 bounds. */
    if (mode == 3) {
        submode = LIST->lists[0].mode;
        if (submode == 1) {
            mode = 2;
        }
    } else if (mode == 4) {
        submode = LIST->lists[0].mode;
        if (submode == 2) {
            mode = 3;
        } else if (submode == 1) {
            mode = 2;
        }
    }
    switch (mode) {
        case 0:
        case 1:
        case 2:
            *x = 0x18;
            *y = 0x14;
            *width = 0x128;
            *height = 0x38;
            break;
        case 3:
            *x = 0x18;
            *y = 0x14;
            *width = 0x128;
            *height = 0x38;
            break;
        /* Only effective mode 4 moves the left edge inward and the bottom edge down. */
        case 4:
            *x = 0x9A;
            *y = 0x14;
            *width = 0x128;
            *height = 0x42;
            break;
    }
}

/* Write the expanded member panel edges (24, 20) to (296, 154). */
void army_org_get_member_preview_bounds(signed short *x, signed short *y, signed short *width, signed short *height) {
    *x = 0x18;
    *y = 0x14;
    *width = 0x128;
    *height = 0x9A;
}

#define DISTANCE(value, center) (((value) - (center) > 0) ? (value) - (center) : (center) - (value))

/*
 * Return an eight pixel square at the edges farthest from (160, 120). Equal distances
 * choose the left edge on X and the bottom edge on Y.
 */
void func_000b47fc(s16 x0, s16 y0, s16 x1, s16 y1,
                   s16 *left, s16 *top, s16 *right, s16 *bottom)
{
    if (DISTANCE(x0, 160) >= DISTANCE(x1, 160)) {
        *left = x0;
        *right = x0 + 8;
    } else {
        *left = x1 - 8;
        *right = x1;
    }
    if (DISTANCE(y0, 120) > DISTANCE(y1, 120)) {
        *top = y0;
        *bottom = y0 + 8;
    } else {
        *top = y1 - 8;
        *bottom = y1;
    }
}
