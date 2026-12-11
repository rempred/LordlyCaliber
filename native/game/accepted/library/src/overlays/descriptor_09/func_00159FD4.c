#include "game/ovl09_draw.h"
#include "game/map_unit.h"
#include "game/cutscene_panels.h"
#include "game/selection_display_rows.h"
#include "game/texture_load_calls.h"
#include "game/character_record.h"
#include "game/army_records.h"
#include "game/combat_draw_commands.h"
#include "game/display_list_cursor.h"
#include "game/stage_site.h"



typedef struct {
    void *record;
    u8 status;
    u8 field05[3];
} SelectionModeOneRow;



typedef struct {
    u8 field_00[3];
    u8 flags;
    u8 field_04[8];
} SelectionMarkerFlagRow;


typedef struct { s32 value[4]; } FourValues;
typedef struct { s32 value[10]; } TenValues;

typedef struct {
    SelectionDisplayRow rows[6];
    FourValues label_x_offsets;
    FourValues label_widths;
    FourValues label_styles;
    TenValues digit_tiles;
    FourValues row_icon_tiles;
} SelectionDrawWork;

extern s32 D_801F0DE0;

static __inline__ u32 footer_nonnegative_quarters(u32 quarters)
{
    return quarters & (u32)((s32)~(s16)quarters >> 31);
}

static __inline__ u32 draw_upper_y_word(s32 y)
{
    s16 quarters = (u32)y * 4;
    if (quarters < 0) {
        quarters = 0;
    }
    return ((u32)quarters & 0xFFC) | 0xE4000000;
}

/* Complete image upload following the fatigue palette. */
static __inline__ void emit_fatigue_image_tail(u8 *image)
{
    COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x071FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480800, 0x18060);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
}

void func_00159FD4(Panel *panel, s32 slot);
void func_0004cb6c(s32, s32, s32, s32, s32, s32, s32);
void func_0004ef34(void *, s32, s32);
void func_0004fe04(u8 *);
void func_000523b4(s32);
s32 func_0005c110(s32);
s32 func_0012E968(void *);
void stage_site_get_owner_faction(u16, s8 *, u8 *);
void func_00151F40(s32, s32, s32);
void func_001520E0(void *, void *, u16, u16, u16);
void func_0015239C(u32);
void func_00152448(u32);
void func_001524F4(s32, s32, s32, s32);

extern const FourValues D_80214DB4;
extern const FourValues D_80214DC4;
extern const FourValues D_80214DD4;
extern const TenValues D_80214DE4;
extern const FourValues D_80214E0C;
extern u8 D_801969BA[];
extern u8 D_8018F480;
extern void *D_801F3654, *D_801F0BCC;
/* The boot stream fills eight consecutive texture slots beginning here. */
extern void *D_801F0B58[];
extern u8 D_80214E74, D_801F0BAB;
extern u16 D_801F0BAA;
extern s32 D_80214E70;
extern u8 D_80213648[];
extern u8 D_80213858[];
extern u8 D_802137D0[];
extern u8 D_80214E24[];
extern u8 D_80214E1C[];
extern u8 D_80214E2C[];
extern u8 D_80214E34[];
extern u8 D_80213784[];
extern u8 D_80213794[];
extern u8 D_80213680[];
extern u8 D_802136A0[];
extern u8 D_8021378C[];
extern u8 D_801EC740[];
extern u8 D_801ECB60[];
extern u8 D_801EC760[];
extern u8 D_802139C8[];
extern u8 D_80213880[];
#define CLIP4(value) (((u32)(value) << 2) & (u32)(~(s32)(s16)((u32)(value) << 2) >> 31) & 0xFFC)
#define FIELD(base, type, offset) (*(type)((u8 *)(base) + (offset)))

static __inline__ u8 build_mode_one_rows(SelectionDisplayRow *rows,
        u8 first_source, u8 row_count, u8 selected_row)
{
    u8 selected_status = 0;
    u8 source_index = first_source;
    u8 current_row = 0;
    if (row_count != 0) {
        do {
            u32 row_number;
            u32 source_number;
            u32 source_offset;
            u32 output_offset;
            SelectionModeOneRow *source_rows;
            SelectionDisplayRow *output;
            void *record;
            u8 *status_address;
            row_number = current_row;
            /* KMC barrier: capture state and source ordinal before forming row addresses. */
            do {
                source_rows = (SelectionModeOneRow *)((u8 *)D_80213778 + 0x358);
                source_number = source_index;
            } while (0);
            /* KMC barrier: keep source and output stride multiplies together. */
            do {
                source_offset = source_number * sizeof(SelectionModeOneRow);
                output_offset = row_number * sizeof(SelectionDisplayRow);
            } while (0);
            record = ((SelectionModeOneRow *)(source_offset + (u8 *)source_rows))->record;
            /* Integer addition keeps the offset first in the target address instruction. */
            output = (SelectionDisplayRow *)(output_offset + (u32)rows);
            /* KMC barrier: preserve store ordering for source_index and field04. */
            do {
                source_index += 1;
                output->field04 = 0;
                output->source_index = source_index;
            } while (0);
            output->field06 = 0xFF;
            output->flags = 0;
            /* KMC barrier: separate status_address base load from preceding row writes. */
            do {
                status_address = (u8 *)D_80213778;
                status_address += source_offset;
            } while (0);
            output->record = record;
            if (((SelectionModeOneRow *)(status_address + 0x358))->status != 0) {
                output->flags = 0x80;
            }
            output->source_index |= 0x80;
            if (row_number == selected_row) {
                status_address = (u8 *)D_80213778;
                status_address += source_offset;
                selected_status = ((SelectionModeOneRow *)(status_address + 0x358))->status;
            }
            current_row++;
        } while (current_row < row_count);
    }
    return selected_status;
}

/* Emit the full highlight texture, clipped rectangle and original restore. */
static __inline__ void draw_full_highlight_at_row(s32 left_x, s32 row_y,
        s32 style, u32 pipe_sync, u32 lookup_mode,
        u32 load_tile_flags, u32 image_header, s32 site_operation)
{
    s16 signed_left_quarters;
    s32 texture_s;
    s32 bottom_y;
    s32 clipped_texture_s;
    u32 rect_first;
    u32 rect_second;

    COMBAT_DRAW_PAIR(lookup_mode, 0x8000);
    COMBAT_DRAW_PAIR(image_header, (u32)D_80213680);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_802136A0);
    COMBAT_DRAW_PAIR(0xF5500000, load_tile_flags);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0706B2AB);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(0xF5480600, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    {
        u32 clipped_right;
        u32 clipped_bottom;
        {
            s16 right_quarters = (u32)(left_x + 9) << 2;
            if (right_quarters < 0) {
                right_quarters = 0;
            }
            clipped_right = (right_quarters & 0xFFC) << 12;
        }
        bottom_y = row_y + (site_operation ? 9 : 12);
        clipped_bottom = draw_upper_y_word(bottom_y);
        rect_first = clipped_right | clipped_bottom;
    }
    {
        u32 packed_left;
        s32 top_y;
        s16 clipped_left_quarters;
        s16 clipped_top_quarters;
        signed_left_quarters = left_x * 4;
        clipped_left_quarters = signed_left_quarters;
        if (clipped_left_quarters < 0) {
            clipped_left_quarters = 0;
        }
        packed_left = ((u32)clipped_left_quarters & 0xFFC) << 12;
        top_y = row_y + (site_operation ? 0 : 3);
        clipped_top_quarters = (u32)top_y * 4;
        if (clipped_top_quarters < 0) {
            clipped_top_quarters = 0;
        }
        rect_second = packed_left | ((u32)clipped_top_quarters & 0xFFC);
    }
    COMBAT_DRAW_PAIR(rect_first, rect_second);
    {
        CombatDrawCommand *rdp_half = g_display_list_cursor++;
        rdp_half->first = 0xE1000000;
        /* Each admitted style selects a nine-texel S offset with five fractional bits. */
        texture_s = (s32)(s16)((style - 1) * 0x120);
        if (signed_left_quarters < 0) {
            clipped_texture_s = signed_left_quarters * 8;
            if (clipped_texture_s > 0) {
                clipped_texture_s = 0;
            }
            rdp_half->second = (u32)(texture_s - clipped_texture_s) << 16;
        } else {
            rdp_half->second = (u32)texture_s << 16;
        }
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(lookup_mode, 0x8000);
}


/* These two status textures use 24 by 9 RGBA16 texels. The packed line
 * and inclusive tile bounds agree with the project's texture field layout.
 * Keep these fixed dimensions as constant expressions: KMC retains extra
 * operations when the same fields are first built through scalar locals. */
#define STATUS_RGBA16_LINE(width) (((width) * 2U + 7U) >> 3)
#define STATUS_RGBA16_LOAD(width, height) \
    (0x07000000U | ((((width) * (height) - 1U) & 0xFFFU) << 12) | \
     (((2048U + STATUS_RGBA16_LINE(width) - 1U) / STATUS_RGBA16_LINE(width)) & 0xFFFU))
#define STATUS_RGBA16_RENDER(width) \
    (0xF5100000U | ((STATUS_RGBA16_LINE(width) & 0x1FFU) << 9))
#define STATUS_TILE_BOUNDS(width, height) \
    (((((width) - 1U) * 4U & 0xFFFU) << 12) | (((height) - 1U) * 4U & 0xFFFU))

/* Draw the army selection panel for the current page. */
void func_00159FD4(Panel *panel, s32 slot) {
    SelectionDrawWork draw_work;
    s8 site_texture_index;
    u8 site_texture_kind;
    s8 detail_texture_index;
    u8 detail_texture_kind;
    Panel *draw_panel;
    s32 panel_slot;
    s32 saved_panel_y;
    u8 header_arrow_flags;
    u8 panel_mode;
    u8 display_row_count;
    SelectionPage *selected_page;
    s32 saved_label_base_y;
    s32 highlight_load_tile_flags;
    SelectionPage *page_ptr;
    float fatigue_fraction;
    s16 footer_left_x_quarters;
    s16 mode_two_first_row;
    s32 bg_left_quarters;
    s16 fill_left_quarters;
    s16 preview_first_index;
    s32 preview_mode_index;
    s32 status_icon_x;
    s32 mode_three_row_index;
    s32 mode_two_first_index;
    s32 mode_two_row_bias;
    u8 *header_icon_data;
    s32 frame_panel_left;
    s32 units_source_index;
    s32 fatigue_fill_height;
    s32 digit_row_y;
    s32 digit_bottom_y;
    s32 status_label_flags;
    s32 frame_bottom;
    s32 header_arrow_bottom_y;
    s32 panel_left_x;
    s32 highlight_index;
    s32 row_draw_x;
    u32 label_pipe_sync;
    u32 label_other_mode;
    MapUnit *fatigue_unit;
    s32 panel_left_anchor;
    s32 first_full_style;
    s32 site_marker_style;
    s32 marker_row_index;
    s32 tens_source_index;
    s32 bg_left_texture_s;
    s32 footer_right_x;
    s32 footer_bottom_y;
    s32 footer_signed_texture_s;
    s32 fill_left_texture_s;
    s32 status_underline_x;
    s32 status_icon_y;
    s32 status_underline_y;
    s32 clamped_row_count;
    s32 status_underline_right;
    s32 status_underline_bottom;
    s32 detail_flag_style;
    s32 status_label_variant;
    s32 member_index_origin;
    s32 draw_y;
    u8 row_selected;
    s32 digit_selected;
    s32 display_row_index;
    s32 fatigue_tile_y;
    s32 status_icon_variant;
    s32 fill_s_word;
    s32 site_flag_style;
    s8 status_panel_mode;
    s8 footer_panel_mode;
    u16 site_record_flags;
    u16 detail_record_flags;
    u8 *plain_label_palette;
    u8 row_icon_index;
    u8 plain_source_index;
    u8 preview_source_tag;
    u8 mode_one_first_source;
    u8 selected_row;
    u8 mode_one_selected_status;
    u8 row_status;

    s32 initial_fade;

    draw_panel = panel;
    panel_slot = slot;
    header_arrow_flags = 0;
    {
    draw_work.label_x_offsets = D_80214DB4;
    draw_work.label_widths = D_80214DC4;
    draw_work.label_styles = D_80214DD4;
    draw_work.digit_tiles = D_80214DE4;
    draw_work.row_icon_tiles = D_80214E0C;

    if (FIELD(((u8 *)draw_panel + panel_slot * 2), s16 *, 0x18) != 0) {
        panel_mode = D_80213778->mode;
        page_ptr = &D_80213778->pages[panel_mode];
        selected_page = page_ptr;
        row_selected = 0;
        clamped_row_count = page_ptr->last_drawn_row + 1;
        if (clamped_row_count >= 7) {
            clamped_row_count = 6;
        }
        display_row_count = (u8) clamped_row_count;
        switch (panel_mode) {
        case 0:
            row_status = func_001584F0(draw_work.rows, selected_page->indices.bytes.first_index, display_row_count);
            goto store_row_status;
        case 1:
            mode_one_first_source = selected_page->indices.bytes.first_index;
            selected_row = selected_page->indices.bytes.selected_index - mode_one_first_source;
            mode_one_selected_status = build_mode_one_rows(draw_work.rows, mode_one_first_source, display_row_count, selected_row);
            D_80214E74 = mode_one_selected_status;
            break;
        case 2:
            mode_two_first_index = selected_page->indices.words.first_index;
            row_status = func_001585DC(draw_work.rows, (u8)mode_two_first_index, display_row_count, (u8)(selected_page->indices.bytes.selected_index - mode_two_first_index));
            goto store_row_status;
        case 3:
            row_status = func_001586AC(draw_work.rows, selected_page->indices.bytes.first_index, display_row_count);
store_row_status:
            D_80214E74 = row_status;
            break;
        }
        if ((s8) D_80213778->pad5F6[0] != 1) {
            header_arrow_flags = 0x80;
        } else if (D_80213778->pad00[0x5C] == D_80213778->pad00[0x5D]) {
            header_arrow_flags |= 0x80;
        }
        {
            panel_left_x = draw_panel->field2C;
            saved_panel_y = draw_panel->field30;
            {
                CombatDrawCommand *_g = g_display_list_cursor;
                _g->first = 0xE7000000;
                _g->second = 0;
                initial_fade = FIELD(((u8 *)draw_panel + panel_slot * 2), s16 *, 0x18);
                g_display_list_cursor = _g + 1;
            }
            display_row_index = 0;
            func_000523b4(initial_fade);
            func_000E4BE0(0x02093576U, 2, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            panel_left_anchor = panel_left_x - 0xC;
            draw_y = saved_panel_y + 0xB;
            row_draw_x = panel_left_x + 0x86;
            while (display_row_index < (s32)display_row_count) {
                if ((draw_work.rows[display_row_index].field06 != 0xFF) && (func_0005c110(0x23) == 0) && (D_801F0DE0 != 0xC)) {
                    func_0004cb6c(row_draw_x, draw_y, row_draw_x + 0xF, draw_y + 0xF, 0, 0, 0);
                }
                draw_y += 0x10;
                display_row_index += 1;
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
            func_001520E0(D_80213858, D_802137D0, 0x10, 0x10, 2);
            draw_y = saved_panel_y + 0xB;
        }
        {
        u8 *marker_row_address;
        s16 marker_count = display_row_count;
        row_draw_x = panel_left_anchor + 0x30;
        display_row_index = 0;
        while (display_row_index < marker_count) {
            if (draw_work.rows[display_row_index].flags & 1) {
                switch (panel_mode) {
                case 0: {
                    s32 next_marker_row;
                    marker_row_index = (s16) selected_page->indices.words.first_index + display_row_index;
                    if (marker_row_index == selected_page->last_drawn_row) {
                        goto select_marker;
                    }
                    next_marker_row = marker_row_index + 1;
                    marker_row_address = (u8 *)D_80213778;
                    marker_row_address += next_marker_row * (s32)sizeof(SelectionMarkerFlagRow);
read_marker_flag:
                    if (((SelectionMarkerFlagRow *)(marker_row_address + 0x60))->flags & 1) {
                        row_selected = 0;
                        marker_row_index = 0;
                        break;
                    } else {
                        row_selected = 1;
                        marker_row_index = 0;
                        break;
                    }
                }
                case 2:
                    mode_two_first_row = (s16) selected_page->indices.words.first_index;
                    row_selected = 1;
                    if ((mode_two_first_row + display_row_index) != selected_page->last_drawn_row) {
                        marker_row_address = (u8 *)D_80213778;
                        mode_two_row_bias = ((SelectionState *)marker_row_address)->pad5F6[1];
                        marker_row_address += (mode_two_row_bias + mode_two_first_row + display_row_index + 1) * (s32)sizeof(SelectionMarkerFlagRow);
                        goto read_marker_flag;
                    }
                    break;
                case 3: {
                    s32 next_marker_row;
                    u8 *mode_three_row_address;

                    mode_three_row_index = (s16) selected_page->indices.words.first_index + display_row_index;
                    if (mode_three_row_index == selected_page->last_drawn_row) {
                        goto select_marker;
                    }
                    next_marker_row = mode_three_row_index + 1;
                    row_selected = 0;
                    mode_three_row_address = (u8 *)D_80213778;
                    mode_three_row_address += next_marker_row * (s32)sizeof(SelectionModeThreeRow);
                    if (((SelectionModeThreeRow *)(mode_three_row_address + 0x3D8))->marker_flags & 1) {
                        break;
                    }
select_marker:
                    row_selected = 1;
                    break;
                }
                }
                if (row_selected != 0) {
                    func_00151F40(row_draw_x, draw_y, 0x57);
                } else {
                    func_00151F40(row_draw_x, draw_y, 0x56);
                }
            }
            display_row_index += 1;
            draw_y += 0x10;
            marker_count = display_row_count;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE2001E01, 0);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        }
        if ((s8) D_80213778->pad5F6[0] == 1) {
            COMBAT_DRAW_PAIR(0xFA000000, 0x1236FF90);
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, 0x50505090);
        }
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            s32 row_y_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * 0x10 + 0xB;
            draw_y = saved_panel_y + row_y_offset;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            CombatDrawCommand *_g = g_display_list_cursor++;
            u32 upper_x = (((panel_left_anchor + 0xA7) * 4) & 0xFFF) << 0xC;
            u32 upper_y = (((draw_y + 0x10) * 4) & 0xFFF) | 0xE4000000;
            _g->first = (s32) (upper_x | upper_y);
            _g->second = (s32) (((((panel_left_anchor + 0xF) * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
        }
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
        COMBAT_DRAW_PAIR(0xE2001E01, 1);
        func_000523b4((s32) FIELD(((u8 *)draw_panel + panel_slot * 2), s16 *, 0x18));
        {
        s32 label_left = panel_left_anchor;
        saved_label_base_y = saved_panel_y;
        if ((s8) D_80213778->pad5F6[0] == 1) {
            u8 *source_bytes = (u8 *)&draw_work.rows + 5;
            s32 row_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * (s32)sizeof(SelectionDisplayRow);
            u8 source_index = source_bytes[row_offset];
            if (source_index != 0xFE) {
                if (source_index & 0x80) {
                    func_0004fe04(D_80214E1C);
                } else {
                    func_0004fe04(D_80214E24);
                }
                {
                u8 *flag_bytes = (u8 *)&draw_work.rows + 7;
                s32 row_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * (s32)sizeof(SelectionDisplayRow);
                if (flag_bytes[row_offset] & 1) {
                    row_draw_x = label_left + 0x38;
                } else {
                    row_draw_x = label_left + 0x2E;
                }
                }
                {
                    s32 selected_index = selected_page->indices.words.selected_index;
                    s32 first_index = (s16)selected_page->indices.words.first_index;
                    s32 label_base_y = saved_label_base_y;
                    s32 row_index = selected_index - first_index;
                    void *label_record = draw_work.rows[row_index].record;
                    s32 row_y_offset = row_index * 16 + 11;
                    s32 label_y = label_base_y + row_y_offset;

                    func_0004ef34(label_record, row_draw_x, label_y + 1);
                }
            }
        }
        {
        s16 plain_label_rows;
        display_row_index = 0;
        func_0004fe04(D_80214E2C);
        draw_y = saved_label_base_y + 0xC;
        plain_label_rows = display_row_count;
        while (display_row_index < plain_label_rows) {
            SelectionDisplayRow *plain_row = &draw_work.rows[display_row_index];
            if (((selected_page->indices.words.selected_index - (s16) selected_page->indices.words.first_index) != display_row_index) || ((s8) D_80213778->pad5F6[0] != 1)) {
                plain_source_index = ((const volatile SelectionDisplayRow *)plain_row)->source_index;
                if (plain_source_index != 0xFE) {
                    plain_label_palette = D_80214E34;
                    if (plain_source_index & 0x80) {
                        plain_label_palette = D_80214E2C;
                    }
                    func_0004fe04(plain_label_palette);
                    row_draw_x = label_left + 0x38;
                    if (!(((const volatile SelectionDisplayRow *)plain_row)->flags & 1)) {
                        row_draw_x = label_left + 0x2E;
                    }
                    func_0004ef34(plain_row->record, row_draw_x, draw_y);
                }
            }
            draw_y += 0x10;
            plain_label_rows = display_row_count;
            display_row_index += 1;
        }
        }
        }
        func_0004fe04(D_80214E2C);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        func_000E4BE0(0x02093576U, 2, 6);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if ((s8) D_80213778->pad5F6[0] == 1) {
            if (draw_work.rows[selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index].source_index & 0x80) {
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80213784);
                COMBAT_DRAW_PAIR(0xE8000000, 0);
                COMBAT_DRAW_PAIR(0xF5000110, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            } else {
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80213794);
                COMBAT_DRAW_PAIR(0xE8000000, 0);
                COMBAT_DRAW_PAIR(0xF5000110, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
            COMBAT_DRAW_PAIR(0xF5400A00, 0x01180200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x01140020);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        {
        u32 highlight_image_header = 0xFD100000;
        s16 label_rows = display_row_count;
        display_row_index = 0;
        while (display_row_index < label_rows) {
            s32 highlight_source_index;
            s32 highlight_source_tag;
            s32 label_detail_y_offset = display_row_index * 0x10 + 0xC;
            s32 label_row_y_offset = display_row_index * 0x10 + 0xB;

            label_pipe_sync = 0xE7000000;
            label_other_mode = 0xE3001001;
            highlight_load_tile_flags = 0x07080200;
            /* Occupy one loop-invariant hoist slot before 0xF3000000 so KMC keeps lui 0xf300 inline. */
            member_index_origin = 0x8000;
            highlight_source_index = draw_work.rows[display_row_index].source_index;
            highlight_source_tag = highlight_source_index & 0xFF;
            if (highlight_source_tag == 0xFF) {
                s32 label_y;
                stage_site_get_owner_faction(D_801F0BAA, &site_texture_index, &site_texture_kind);
                row_draw_x = panel_left_anchor + 0x19;
                label_y = label_row_y_offset;
                draw_y = saved_panel_y + label_y;
                if (site_texture_index < 0) {
                    func_000E4BE0(0x02093576U, 2, 8);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x28, draw_y + 0xF, 0, 0, 0);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                } else {
                    row_draw_x = panel_left_anchor + 0x18;
                    draw_y += 2;
                    COMBAT_DRAW_PAIR(label_other_mode, 0);
                    COMBAT_DRAW_PAIR(highlight_image_header, (u32)D_801F0B58[site_texture_index]);
                    COMBAT_DRAW_PAIR(0xF5100000, highlight_load_tile_flags);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x0710319A);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    COMBAT_DRAW_PAIR(0xF5100A00, 0x00080200);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x4C030);
                    func_00151F40(row_draw_x, draw_y, 0x6B);
                    COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    COMBAT_DRAW_PAIR(label_other_mode, (u32)member_index_origin);
                }
                site_record_flags = g_stage_site_records[D_801F0BAB].flags;
                site_flag_style = 0;
                if (site_record_flags & 0x100) {
                    site_flag_style = 1;
                } else if (site_record_flags & 0x200) {
                    site_flag_style = 2;
                }
                first_full_style = site_flag_style & 0xFF;
                if (first_full_style != 0) {
                    draw_full_highlight_at_row(row_draw_x - 9, draw_y, first_full_style,
                        label_pipe_sync, label_other_mode,
                        highlight_load_tile_flags, highlight_image_header, 0);
                }
            } else {
                if (!(highlight_source_index & 0x80)) {
                    func_00151BA8(panel_left_anchor + 0x19, saved_panel_y + label_detail_y_offset);
                } else if (draw_work.rows[display_row_index].field04 & 1) {
                    func_00151BA8(panel_left_anchor + 0x19, saved_panel_y + label_detail_y_offset);
                } else if (highlight_source_tag != 0xFE) {
                    /* Keep mode_one in  across the else-branch compare without triggering loop hoisting
                     * or combine zero_extend folding on panel_mode. */
                    s32 pm = panel_mode;
                    s32 mode_one = 1;
                    if (pm == mode_one) {
                        s32 highlight_member_index = highlight_source_tag & 0x7F;
                        s32 base_y = saved_panel_y;
                        s32 row_y = label_detail_y_offset;
                        u16 location_lookup_index;

                        draw_y = base_y + row_y + 1;
                        highlight_index = (s8)highlight_member_index - 1;
                        location_lookup_index = (u16)(highlight_member_index - 1);
                        stage_site_get_owner_faction(location_lookup_index, &detail_texture_index, &detail_texture_kind);
                        mode_one = 0;
                        detail_flag_style = 0;
                        row_draw_x = panel_left_anchor + 0x18;
                        if (detail_texture_index >= 0) {
                            COMBAT_DRAW_PAIR(label_other_mode, 0);
                            COMBAT_DRAW_PAIR(highlight_image_header, (u32)D_801F0B58[detail_texture_index]);
                            COMBAT_DRAW_PAIR(0xF5100000, highlight_load_tile_flags);
                            COMBAT_DRAW_PAIR(0xE6000000, 0);
                            COMBAT_DRAW_PAIR(0xF3000000, 0x0710319A);
                            COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                            COMBAT_DRAW_PAIR(0xF5100A00, 0x00080200);
                            COMBAT_DRAW_PAIR(0xF2000000, 0x4C030);
                            func_00151F40(row_draw_x, draw_y, 0x6B);
                            COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                            COMBAT_DRAW_PAIR(label_other_mode, (u32)member_index_origin);
                        }
                        detail_record_flags = g_stage_site_records[(u8)highlight_index].flags;
                        if (detail_record_flags & 0x100) {
                            detail_flag_style = 1;
                        } else if (detail_record_flags & 0x200) {
                            detail_flag_style = 2;
                        }
                        site_marker_style = detail_flag_style & 0xFF;
                        row_draw_x -= 9;
                        if (site_marker_style != 0) {
                            draw_y += 3;
                            draw_full_highlight_at_row(row_draw_x, draw_y, site_marker_style,
                                label_pipe_sync, label_other_mode,
                                highlight_load_tile_flags, highlight_image_header, 1);
                        }
                    } else {
                        func_00152448((u32)D_8021378C);
                        if (((selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) != display_row_index) ||
                            ((s8)D_80213778->pad5F6[0] != mode_one)) {
                            digit_selected = 0;
                        } else {
                            digit_selected = 1;
                        }
                        row_draw_x = panel_left_anchor + 25;
                        tens_source_index = draw_work.rows[display_row_index].source_index & ~0x80;
                        digit_row_y = saved_panel_y;
                        digit_row_y += label_row_y_offset;
                        highlight_index = tens_source_index / 10;
                        draw_y = digit_row_y + 4;
                        if (highlight_index != 0) {
                            func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x1F, digit_row_y + 0xC, draw_work.digit_tiles.value[highlight_index], 0, digit_selected);
                        }
                        units_source_index = draw_work.rows[display_row_index].source_index & ~0x80;
                        digit_bottom_y = digit_row_y + 0xC;
                        highlight_index = units_source_index / 10;
                        highlight_index = units_source_index - highlight_index * 10;
                        func_0004cb6c(panel_left_anchor + 0x20, draw_y, panel_left_anchor + 0x26, digit_bottom_y, draw_work.digit_tiles.value[highlight_index], 0, digit_selected);
                        func_0004cb6c(panel_left_anchor + 0x28, draw_y, panel_left_anchor + 0x2A, digit_bottom_y, 0x46, 0, digit_selected);
                        COMBAT_DRAW_PAIR(label_pipe_sync, 0);
                    }
                }
            }
            display_row_index += 1;
            label_rows = display_row_count;
        }
        }
        func_000e495c(8);
        D_8018F480 = 0;
        if (func_0005c110(0x23) == 0) {
            func_000E4BE0(0x0218E9B4U, 0x1B, 0);
        }
        row_draw_x = panel_left_anchor + 0x95;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
        u8 *record_member_base = g_squad_records[0].members;
        display_row_index = 0;
        draw_y = saved_panel_y + 0xE;
        while (display_row_index < (s32)display_row_count) {
                row_icon_index = draw_work.rows[display_row_index].field06;
                if (row_icon_index != 0xFF) {
                    s32 squad_index = 0xC;

                    if (D_801F0DE0 != squad_index) {
                        if ((func_0005c110(0x23) != 0) && (D_801F0DE0 != squad_index)) {
                            u32 y_sign;
                            u32 y_quarters;
                            s32 group_slot;
                            union {
                                s32 axis;
                                u32 upper_word;
                                CombatDrawCommand *next;
                            } rectangle;
                            u32 background_left_clip;
                            u32 background_lower_word;
                            u32 tile_v;
                            u32 fill_left_clip;

                            squad_index = func_00158380((s8)D_80213778->mode, display_row_index, D_80213778->pages,
                                &D_80213778->list.bytes[0x0], &D_80213778->list.bytes[0x258], &D_80213778->list.bytes[0x2F8]);
                            fatigue_unit = g_map_unit_ptrs[squad_index];
                            group_slot = ((fatigue_unit->flags & 0x80) == 0) * 4;
                            digit_selected = 0;
                            if (group_slot < 5) {
                                for (; group_slot < 5; ++group_slot) {
                                    u8 *member;
                                    s32 member_slot;
                                    u8 use_other_pool;
                                    s32 group_index_or_source;

                                    if (fatigue_unit->flags & 0x80) {
                                        u8 *group_members;

                                        group_index_or_source = func_0012E968(fatigue_unit);

                                        if (group_index_or_source == 0xFF) {
                                            continue;
                                        }
                                        group_members = ((u8 (*)[11])D_801969BA)[group_index_or_source];
                                        squad_index = group_members[group_slot];
                                        if (squad_index == 0xFF) {
                                            continue;
                                        }
                                    }
                                    {
                                        /* Keep the 25-byte record stride staged before the row source read.
                                         * KMC moves that read earlier for a single sizeof(record) multiply. */
                                        s32 record_byte_offset = squad_index * 2;
                                        record_byte_offset += squad_index;
                                        record_byte_offset *= 8;
                                        record_byte_offset += squad_index;
                                        group_index_or_source = draw_work.rows[display_row_index].source_index;
                                        use_other_pool = group_index_or_source & 0x80;
                                        member = (u8 *)((u32)record_byte_offset + (u32)record_member_base);
                                    }
                                    for (member_slot = 0; member_slot < 5; ++member_slot) {
                                        u8 member_id = member[member_slot];
                                        u32 fatigue;

                                        if (use_other_pool && !(draw_work.rows[display_row_index].field04 & 1)) {
                                            u32 member_index = (u8)member_id;
                                            if ((member_index == 0) | (member_index >= 100)) {
                                                continue;
                                            }
                                            if (g_player_character_records[member_index].record.hp == 0 ||
                                                (g_player_character_records[member_index].record.status_flags & 4)) {
                                                continue;
                                            }
                                            fatigue = g_player_character_records[member_index].record.fatigue;
                                            if ((u32)digit_selected < fatigue) {
                                                digit_selected = fatigue;
                                            }
                                        } else {
                                            u32 member_index = (u8)member_id;
                                            if ((member_index == 0) | (member_index >= 100)) {
                                                continue;
                                            }
                                            if (g_scenario_character_records[member_index].hp == 0 ||
                                                (g_scenario_character_records[member_index].status_flags & 4)) {
                                                continue;
                                            }
                                            fatigue = g_scenario_character_records[member_index].fatigue;
                                            if ((u32)digit_selected < fatigue) {
                                                digit_selected = fatigue;
                                            }
                                        }
                                    }
                                }
                            }
                            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801EC740);
                            COMBAT_DRAW_PAIR(0xE8000000, 0);
                            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
                            COMBAT_DRAW_PAIR(0xE6000000, 0);
                            COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            if ((selected_page->indices.words.selected_index - (s16) selected_page->indices.words.first_index) == display_row_index) {
                                emit_fatigue_image_tail(D_801ECB60);
                            } else {
                                emit_fatigue_image_tail(D_801EC760);
                            }
                            fatigue_fraction = (float)(s32)digit_selected / 100.0f;
                            fatigue_tile_y = 0;
                            if (fatigue_fraction >= 0.7f) {
                                fatigue_tile_y = 0x10;
                            }
                            {
                                CombatDrawCommand *p = gTitleCardDisplayListCursor;
                                ((volatile CombatDrawCommand *)p)->first = 0xE7000000;
                                ((volatile CombatDrawCommand *)p)->second = 0;
                                rectangle.next = p + 1;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.next = p + 2;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.upper_word = ((((u32)(draw_y + 12) * 4U) & (u32)(~(s32)(s16)((u32)(draw_y + 12) * 4U) >> 31) & 0xFFF) | 0xE4000000U);
                                rectangle.upper_word = ((((panel_left_anchor + 0xA2) * 4) & ((s32) ~(s16) ((panel_left_anchor + 0xA2) * 4) >> 0x1F) & 0xFFC) << 0xC) | rectangle.upper_word;
                                p[1].first = (s32)rectangle.upper_word;
                                rectangle.axis = row_draw_x - 3;
                                background_left_clip = (u32)rectangle.axis * 4U;
                                bg_left_quarters = (s16)background_left_clip;
                                background_left_clip &= (u32)(~bg_left_quarters >> 31);
                                background_left_clip &= 0xFFC;
                                background_left_clip <<= 12;
                                rectangle.upper_word = (((u32)(draw_y - 3) * 4U) & (u32)(~(s32)(s16)((u32)(draw_y - 3) * 4U) >> 31) & 0xFFF);
                                background_lower_word = background_left_clip | rectangle.upper_word;
                                rectangle.next = p + 3;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.upper_word = 0xE1000000;
                                p[2].first = (s32)rectangle.upper_word;
                                fatigue_fill_height = (s32)(fatigue_fraction * 16.0f);
                                fatigue_fill_height = 0x10 - fatigue_fill_height;
                                tile_v = ((u32)fatigue_tile_y << 5) & 0xFFFF;
                                p[1].second = background_lower_word;
                                if (bg_left_quarters < 0) {
                                    bg_left_texture_s = bg_left_quarters * 8;
                                    p[2].second = (s32) (((0U - (u32)(bg_left_texture_s & (0 - (bg_left_texture_s < 1)))) << 16) | tile_v);
                                } else {
                                    p[2].second = tile_v;
                                }
                            }
                            {
                                CombatDrawCommand *p = gTitleCardDisplayListCursor;
                                u32 fatigue_fill_tile;
                                u32 fill_y_quarters;
                                {
                                    u32 dsdx = 0x04000400;
                                    gTitleCardDisplayListCursor = p + 1;
                                    p[0].first = 0xF1000000;
                                    p[0].second = dsdx;
                                    p[1].first = 0xE7000000;
                                    p[1].second = 0;
                                    p[2].first = 0xE7000000;
                                }
                                /* KMC barrier: prevent hoisting display list cursor stores above pipe sync. */
                                do {
                                } while (0);
                                ((volatile CombatDrawCommand *)p)[2].second = 0;
                                rectangle.next = p + 2;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.next = p + 3;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.next = p + 4;
                                gTitleCardDisplayListCursor = rectangle.next;
                                rectangle.upper_word = ((((u32)(draw_y + 12) * 4U) & (u32)(~(s32)(s16)((u32)(draw_y + 12) * 4U) >> 31) & 0xFFF) | 0xE4000000U);
                                rectangle.upper_word = ((((panel_left_anchor + 0xA2) * 4) & ((s32) ~(s16) ((panel_left_anchor + 0xA2) * 4) >> 0x1F) & 0xFFC) << 0xC) | rectangle.upper_word;
                                ((volatile CombatDrawCommand *)p)[3].first = (s32)rectangle.upper_word;
                                rectangle.axis = row_draw_x - 3;
                                fill_left_clip = (u32)rectangle.axis * 4U;
                                fill_left_quarters = (s16)fill_left_clip;
                                fill_left_clip &= (u32)(~(s32)fill_left_quarters >> 31);
                                fill_left_clip &= 0xFFC;
                                fill_left_clip <<= 12;
                                rectangle.axis = fatigue_fill_height + 0xFFFD;
                                rectangle.axis = draw_y + rectangle.axis;
                                fill_y_quarters = (u32)rectangle.axis * 4U;
                                rectangle.axis = (s16)fill_y_quarters;
                                fill_left_clip |= fill_y_quarters & (u32)(~rectangle.axis >> 31) & 0xFFC;
                                gTitleCardDisplayListCursor = p + 5;
                                p[4].first = 0xE1000000;
                                fatigue_fill_tile = (((fatigue_fill_height + fatigue_tile_y) << 5) & 0xFFFF);
                                p[3].second = fill_left_clip;
                                if (fill_left_quarters < 0) {
                                    fill_left_texture_s = fill_left_quarters * 8;
                                    fill_s_word = (0x200U - (u32)(fill_left_texture_s & (0 - (fill_left_texture_s < 1)))) << 16;
                                    p[4].second = (s32) (fatigue_fill_tile | fill_s_word);
                                } else {
                                    p[4].second = (s32) (fatigue_fill_tile | 0x02000000);
                                }
                            }
                            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                        } else {
                            func_0004cb6c(row_draw_x, draw_y, row_draw_x + 9, draw_y + 9, draw_work.row_icon_tiles.value[row_icon_index], 0, 0);
                        }
                    }
                }
                draw_y += 0x10;
                display_row_index += 1;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000E4BE0(0x02093576U, 2, 2);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if (panel_mode == 3) {
            row_selected = 2;
            if (((SelectionModeThreeRow *)((u8 *)D_80213778 + 0x3D8))[0].source_index & 0x80) {
                preview_first_index = (s16)selected_page->indices.words.first_index;
                if (preview_first_index != 0) {
                    s32 previous_row = preview_first_index - 1;
                    SelectionModeThreeRow *rows = (SelectionModeThreeRow *)((u8 *)D_80213778 + 0x3D8);

                    preview_source_tag = rows[previous_row].source_index;
                    if (preview_source_tag & 0x80) {
                        row_selected = 3;
                        if ((preview_source_tag & 0xFF) == 0xFE) {
                            row_selected = 2;
                            preview_mode_index = 0;
                        }
                    }
                } else {
                    row_selected = 3;
                }
            }
        } else {
            row_selected = panel_mode;
        }
        preview_mode_index = row_selected & 0xFF;
        row_draw_x = panel_left_anchor + draw_work.label_x_offsets.value[preview_mode_index];
        /* Prevent cse1/cse2 from folding draw_y back into spilled saved_panel_y; combine simplifies
         * this to a single load (lw s3, 212(sp)) scheduled in the table-lookup load-delay slot. */
        draw_y = saved_panel_y + panel_left_anchor;
        draw_y -= panel_left_anchor;
        if (preview_mode_index == 2) {
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F3654);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5102A00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x14C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                CombatDrawCommand *_g = g_display_list_cursor++;
                u32 upper_x = ((((u32)row_draw_x + 31U) * 4U) & 0xFFFU) << 12;
                u32 upper_y = ((((u32)draw_y + 8U) * 4U) & 0xFFFU) | 0xE4000000;
                _g->first = (s32)(upper_x | upper_y);
                _g->second = (s32) ((((row_draw_x * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
            }
            COMBAT_DRAW_PAIR(0xE1000000, 0);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        } else {
            if (D_801F0DE0 == 0xC) {
                row_draw_x -= 0xC;
            }
            func_0004cb6c(row_draw_x, draw_y, (row_draw_x + draw_work.label_widths.value[preview_mode_index]) - 1, draw_y + 7, 0, draw_work.label_styles.value[preview_mode_index], 0);
        }
        {
            row_draw_x = panel_left_anchor + 0x1B;
            draw_y = saved_panel_y + 3;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (s32) D_801F3654);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5102A00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x14C03C);
            if ((panel_mode == 0) || ((panel_mode == 3) && (D_80214E70 != 0))) {
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                {
                    CombatDrawCommand *_g = g_display_list_cursor++;
                    u32 upper_x = ((((u32)panel_left_anchor + 39U) * 4U) & 0xFFFU) << 12;
                    u32 upper_y = ((((u32)saved_panel_y + 11U) * 4U) & 0xFFFU) | 0xE4000000;
                    _g->first = (s32)(upper_x | upper_y);
                    _g->second = (s32) ((((row_draw_x * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
                }
                COMBAT_DRAW_PAIR(0xE1000000, 0x07200000);
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_001524F4(draw_panel->field2C - 0x10, FIELD(draw_panel, s32 *, 0x80) - 2, draw_panel->field34, FIELD(draw_panel, s32 *, 0x88) + 8);
        status_panel_mode = (s8) D_80213778->mode;
        if ((status_panel_mode != 1) && (D_801F0DE0 != 0xC)) {
            if ((((status_panel_mode == 0) | (status_panel_mode == 2)) != 0) || (status_panel_mode == 3)) {
                s32 view_active;
                s32 status_label_y;
                if (func_0005c110(0x23) != 0) {
                    s32 status_origin_y = saved_panel_y;
                    status_icon_x = panel_left_anchor + 0x8E;
                    status_icon_y = status_origin_y + 0x6E;
                    row_draw_x = panel_left_anchor + 0x8D;
                    status_icon_variant = 1;
                    status_label_variant = 0;
                    status_label_y = status_origin_y + 3;
                } else {
                    s32 status_origin_y = saved_panel_y;
                    status_icon_x = panel_left_anchor + 0x8E;
                    status_icon_y = status_origin_y + 3;
                    row_draw_x = status_icon_x;
                    status_icon_variant = 0;
                    status_label_variant = 1;
                    status_label_y = status_origin_y + 0x6E;
                }
                {
                    s32 column_offset = (status_icon_variant & 0xFF) - 0x18;
                    s32 row_offset = (status_icon_variant & 0xFF) - 8;
                    s32 right = status_icon_x - column_offset;
                    s32 bottom = status_icon_y - row_offset;
                    func_0004cb6c(status_icon_x, status_icon_y, right, bottom - 1, 0x20, 0, 0);
                }
                D_8018F480 = 0;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                func_000E4FE4(0x02093576U, 2, 2, 0xBU, 8);
                status_label_flags = status_label_variant & 0xFF;
                {
                    s32 right_inset = status_label_flags - 0x1C;
                    s32 right = row_draw_x - right_inset;
                    func_0004cb6c(row_draw_x, status_label_y, right, status_label_y + 6, 0, 1, 0);
                }
                if (status_label_flags == 0) {
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    func_000E4FE4(0x02093576U, 2, 2, 0xCU, 8);
                    status_underline_x = row_draw_x;
                    status_underline_y = status_label_y + 7;
                    status_underline_right = status_underline_x + 0x1C;
                    status_underline_bottom = status_underline_y;
                    func_0004cb6c(status_underline_x, status_underline_y, status_underline_right, status_underline_bottom, 0, 0, 0);
                }
            } else {
                func_0004cb6c(panel_left_anchor + 0x8E, saved_panel_y + 3, panel_left_anchor + 0xA6, saved_panel_y + 0xA, 0x20, 0, 0);
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        if ((s8) D_80213778->mode == 3) {
            s16 mode_three_rows = display_row_count;

            display_row_index = 0;
            draw_y = saved_label_base_y + 0x10;
            while (display_row_index < mode_three_rows) {
                    if (draw_work.rows[display_row_index].source_index == 0xFE) {
                        s32 first_page_row;
                        s32 page_row;
                        const u8 *flag_address;
                        u8 has_label;

                        func_000E4C54(0x02093576U, 3, 0);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        COMBAT_DRAW_PAIR(0xF5400200, 0x01014200);
                        COMBAT_DRAW_PAIR(0xF2000000, 0x0101C01C);
                        frame_bottom = draw_y + 5;
                        frame_panel_left = draw_panel->field2C;
                        row_draw_x = frame_panel_left - 4;
                        func_0004cb6c(row_draw_x, draw_y, frame_panel_left + 0xA3, frame_bottom, 0, 0, 1);
                        row_draw_x += draw_panel->field34 - draw_panel->field2C;
                        func_0004cb6c(row_draw_x, draw_y, row_draw_x + 7, frame_bottom, 8, 0, 0);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        first_page_row = (s16)selected_page->indices.words.first_index;
                        page_row = first_page_row + display_row_index + 1;
                        has_label = D_80213778->mode_three_rows[page_row].label_flags;
                        if (has_label != 0) {
                            row_draw_x = panel_left_anchor + draw_work.label_x_offsets.value[1];
                            func_000E4BE0(0x02093576U, 2, 2);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            func_0004cb6c(row_draw_x, draw_y, (row_draw_x + draw_work.label_widths.value[1]) - 1, draw_y + 7, 0, draw_work.label_styles.value[1], 0);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                        } else {
                            row_draw_x = panel_left_anchor + draw_work.label_x_offsets.value[2];
                            COMBAT_DRAW_PAIR(0xE3001001, 0);
                            COMBAT_DRAW_PAIR(0xFD100000, (s32)D_801F3654);
                            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                            COMBAT_DRAW_PAIR(0xE6000000, 0);
                            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            COMBAT_DRAW_PAIR(0xF5102A00, 0x80200);
                            COMBAT_DRAW_PAIR(0xF2000000, 0x14C03C);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            {
                                CombatDrawCommand *_g = g_display_list_cursor++;
                                u32 upper_x = ((((u32)row_draw_x + 0x1FU) * 4) & 0xFFFU) << 12;
                                u32 upper_y = ((((u32)draw_y + 8U) * 4) & 0xFFFU) | 0xE4000000;
                                _g->first = (s32)(upper_x | upper_y);
                                _g->second = (s32) ((((row_draw_x * 4) & 0xFFF) << 0xC) | ((draw_y * 4) & 0xFFF));
                            }
                            COMBAT_DRAW_PAIR(0xE1000000, 0);
                            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            COMBAT_DRAW_PAIR(0xE7000000, 0);
                            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                        }
                    }
                    display_row_index += 1;
                    draw_y += 0x10;
                    mode_three_rows = display_row_count;
            }
        }
        {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        display_row_index = 0;
        while (display_row_index < (s32)display_row_count) {
                SelectionDisplayRow *row = &draw_work.rows[display_row_index];
                s32 row_y_offset = display_row_index * 0x10 + 0xB;
                if (row->field04 & 0x80) {
                    s32 row_y;

                    row_draw_x = panel_left_anchor + 0xE;
                    D_8018F480 = 1;
                    row_y = saved_panel_y + row_y_offset;
                    draw_y = row_y + 4;
                    COMBAT_DRAW_PAIR(0xE3001001, 0);
                    COMBAT_DRAW_PAIR(0xFD100000, (s32)D_801F0BCC);
                    COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, STATUS_RGBA16_LOAD(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(STATUS_RGBA16_RENDER(24U), 0x00080200);
                    COMBAT_DRAW_PAIR(0xF2000000, STATUS_TILE_BOUNDS(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        u32 rx = (((u32)(panel_left_anchor + 0x18) * 4U) & 0xFFFU) << 12;
                        u32 upper_y_header = ((((u32)(row_y + 0xD) * 4U) & 0xFFFU) | 0xE4000000U);
                        COMBAT_DRAW_PAIR(
                            (s32)(rx | upper_y_header),
                            (s32)(((((u32)row_draw_x * 4U) & 0xFFFU) << 12) | (((u32)draw_y * 4U) & 0xFFFU)));
                    }
                    COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
                    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                }
                if (row->flags & 0x80) {
                    s32 row_y;

                    row_draw_x = panel_left_anchor + 0xA0;
                    D_8018F480 = 1;
                    row_y = saved_panel_y + row_y_offset;
                    draw_y = row_y + 4;
                    COMBAT_DRAW_PAIR(0xE3001001, 0);
                    COMBAT_DRAW_PAIR(0xFD100000, (s32)D_801F0BCC);
                    COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, STATUS_RGBA16_LOAD(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(STATUS_RGBA16_RENDER(24U), 0x00080200);
                    COMBAT_DRAW_PAIR(0xF2000000, STATUS_TILE_BOUNDS(24U, 9U));
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        u32 rx = (((u32)(panel_left_anchor + 0xA6) * 4U) & 0xFFFU) << 12;
                        u32 upper_y_header = ((((u32)(row_y + 0xD) * 4U) & 0xFFFU) | 0xE4000000U);
                        COMBAT_DRAW_PAIR(
                            (s32)(rx | upper_y_header),
                            (s32)(((((u32)row_draw_x * 4U) & 0xFFFU) << 12) | (((u32)draw_y * 4U) & 0xFFFU)));
                    }
                    COMBAT_DRAW_PAIR(0xE1000000, 0x02400000);
                    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                }
                display_row_index += 1;
        }
        }
        }
        func_001524F4(draw_panel->field2C - 0x10, FIELD(draw_panel, s32 *, 0x80) - 2, draw_panel->field34 + 8, FIELD(draw_panel, s32 *, 0x88) + 8);
        if ((s8) D_80213778->pad5F6[0] == 1) {
            if (!(header_arrow_flags & 0x80)) {
                if (!(D_80213778->flag5F3 & 0x80)) {
                    row_draw_x = panel_left_anchor + 0x28;
                    draw_y = saved_panel_y - 1;
                    func_000E4FE4(0x02093576U, 2, 2, 9U, 8);
                    header_arrow_bottom_y = saved_panel_y + 6;
                    func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x2F, header_arrow_bottom_y, 0, 0, 0);
                    func_0004cb6c(panel_left_anchor + 0x83, draw_y, panel_left_anchor + 0x89, header_arrow_bottom_y, 8, 0, 0);
                }
                header_icon_data = FIELD(D_80213778, u8 **, 0x63C);
                row_draw_x = panel_left_anchor + 0x2F;
                draw_y = saved_panel_y - 1;
                func_001520E0(header_icon_data + 0x20, header_icon_data + 0x2E0, 0x30, 8, 2);
                func_00151F40(row_draw_x, draw_y, 0x60);
                func_00151F40(panel_left_anchor + 0x72, draw_y, 0x61);
            }
            footer_panel_mode = (s8) D_80213778->mode;
            if ((((footer_panel_mode == 0) | (footer_panel_mode == 2)) != 0) || ((footer_panel_mode == 3) && (D_801F0DE0 != 0xC))) {
                row_draw_x = panel_left_anchor + 0x83;
                if (!(D_80213778->flag5F3 & 0x80)) {
                    draw_y = saved_panel_y + 0x6E;
                    func_000E4FE4(0x02093576U, 2, 2, 0xBU, 8);
                    func_0004cb6c(row_draw_x, draw_y, panel_left_anchor + 0x89, saved_panel_y + 0x75, 0x1D, 1, 0);
                }
                row_draw_x = panel_left_anchor + 0x60;
                draw_y = saved_panel_y + 0x6E;
                func_0015239C((u32)D_802139C8);
                {
                    u32 render_or_right;
                    u32 clipped_right;
                    u32 rect_first;
                    u32 rect_second;

                    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_80213880);
                    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x0709F19A);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xF5480A00, 0);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x9C01C);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    footer_right_x = panel_left_anchor + 0x81;
                    render_or_right = (u32)footer_right_x * 4;
                    clipped_right = footer_nonnegative_quarters(render_or_right);
                    footer_bottom_y = saved_panel_y + 0x76;
                    footer_left_x_quarters = row_draw_x * 4;
                    rect_first = ((clipped_right & 0xFFC) << 12) | draw_upper_y_word(footer_bottom_y);
                    rect_second = (u32) ((((row_draw_x * 4) & ((s32) ~footer_left_x_quarters >> 0x1F) & 0xFFC) << 0xC) | ((draw_y * 4) & ((s32) ~(s16) (draw_y * 4) >> 0x1F) & 0xFFC));
                    COMBAT_DRAW_PAIR(rect_first, rect_second);
                    {
                        CombatDrawCommand *rdp_foot_half = g_display_list_cursor++;
                        rdp_foot_half->first = 0xE1000000;
                        if (footer_left_x_quarters < 0) {
                            footer_signed_texture_s = footer_left_x_quarters * 8;
                            rdp_foot_half->second = (s32) ((0U - (u32)(footer_signed_texture_s & (0 - (footer_signed_texture_s < 1)))) << 16);
                        } else {
                            rdp_foot_half->second = 0;
                        }
                    }
                }
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
            func_000E4DC8(0x02093576U, 2, 5);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                s32 horizontal_offset = (D_80213778->field5F5 & 0x7F) - 4;
                s32 vertical_offset = (selected_page->indices.words.selected_index - (s16)selected_page->indices.words.first_index) * 0x10 + 0xB;
                s32 marker_y = saved_panel_y + vertical_offset;
                func_00151F40(panel_left_anchor - horizontal_offset, marker_y + 2, 0x6C);
            }
        }
        {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            if (selected_page->first_drawn_row <= selected_page->last_drawn_row) {
                func_000535d0(draw_panel, (u32) selected_page->indices.bytes.first_index, (u8)selected_page->first_drawn_row, (u8)selected_page->last_drawn_row, draw_panel->field34 - 4, draw_panel->field30 + 0xC, draw_panel->field38 - 0xC);
            }
        }
    }
    }
}
