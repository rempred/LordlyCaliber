/*
 * Draw unlocked Pedra names, icons, charge bars and the selection cursor.
 * Scale each bar from the remaining timer and flash the ready badge when
 * the timer reaches zero.
 */
#include "game/scenario_177ed0.h"
#include "game/scenario_panel_rect.h"
#include "game/rect_0015f964.h"
#include "game/icon_coordinate.h"
#include "game/indexed_record_lookup.h"
#include "game/dialogue_text.h"

#define SCENARIO_TEXTURE(image, load_tile, load_size, render_header, render_tile, render_size) \
    COMBAT_DRAW_PAIR(0xFD500000u, (u32)(image)) \
    COMBAT_DRAW_PAIR(0xF5500000u, (load_tile)) \
    COMBAT_DRAW_PAIR(0xE6000000u, 0) \
    COMBAT_DRAW_PAIR(0xF3000000u, (load_size)) \
    COMBAT_DRAW_PAIR(0xE7000000u, 0) \
    COMBAT_DRAW_PAIR((render_header), (render_tile)) \
    COMBAT_DRAW_PAIR(0xF2000000u, (render_size))

extern int event_flag_test(s16);
extern void func_000523b4(int), stage_map_load_palette_256(u32), stage_map_load_palette_16(u32);
extern void func_0004ef34(void *, s32, s32);
extern void panel_draw_selection_cursor(s32, s32);
extern u8 D_80219F00_177ED0[], D_8021C1E0[], D_8021C718[], D_8021C8A0_177ED0[];
extern u16 D_8021BFD8[], D_8021C4E8[], D_8021C510[], D_8021C980_177ED0[];
extern const u8 D_8021CA38[], D_8021CA40[], D_8021CA48[];
extern u8 D_80219EE8, D_80218D90, D_8021C9A4_177ED0, *D_801F3614;
extern s32 D_8021C9A0_177ED0;

static inline u8 count_units(void) {
    u8 count = 0;
    int i;
    for (i = 0; i < 6; ++i) {
        if (event_flag_test(i + 5)) {
            count++;
        }
    }
    return count;
}

static inline int select_unit(u8 ordinal) {
    u8 count = 0;
    int i;
    for (i = 0; i < 6; ++i) {
        if (event_flag_test(i + 5)) {
            if (count == ordinal) {
                break;
            }
            count++;
        }
    }
    return i;
}

#define ROW_PIXEL(row, inset) (((row) * 16) + ((row) + (inset)))
#define ROW_RECT(x0, y0, x1, y1) \
    PANEL_RECT(x0, y0, x1, y1, 0, 0) \
    COMBAT_DRAW_PAIR(0xE7000000, 0)
#define LOAD_STRIP(image, load, tile, size) \
    SCENARIO_TEXTURE(image, 0x07000000, load, tile, 0, size)

#define PANEL_ALPHA(panel, page) (((s16 *)((u8 *)(panel) + 0x18))[page])

void func_0017A660(Panel *panel, s32 page) {
    int cursor_offset_x;
    int badge_origin_y;
    int footer_inset;
    s32 left;
    u8 count, unit;
    int top, i, row_y, width, offset;
    u8 *images;

    if (!PANEL_ALPHA(panel, page)) {
        return;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0)
    func_000523b4(PANEL_ALPHA(panel, page));
    count = count_units();
    top = 130 - ((count * 17 + 30) >> 1);
    images = D_80219F00_177ED0;
    stage_map_load_palette_256((u32)D_8021BFD8);
    left = 80;
    for (i = 0; i < 12; ++i) {
        LOAD_STRIP(images + i * 336, 0x070A7062, 0xF5482A00, 0x29C004)
        ROW_RECT(left, top + i * 2, left + 162, top + (int)((u32)i * 2 + 2))
    }
    for (i = 0; i < count; ++i) {
        row_y = i * 17 + 24;
        LOAD_STRIP(images + 0x1068, 0x072F3062, 0xF5482A00, 0x29C020)
        ROW_RECT(left, top + row_y, left + 162, top + row_y + 9)
        LOAD_STRIP(images + 0x1650, 0x0729F062, 0xF5482A00, 0x29C01C)
        ROW_RECT(left, top + row_y + 9, left + 162, top + row_y + 17)
    }
    LOAD_STRIP(images + 0x1C38, 0x0724B062, 0xF5482A00, 0x29C018)
    footer_inset = 24;
    ROW_RECT(left, top + (footer_inset + count * 17), left + 162, top + (footer_inset + count * 17) + 7)
    stage_map_draw_selection_highlight(left + 6, left + 96, top + (s16)(D_80219EE8 * 17 + 24), top + (s16)(D_80219EE8 * 17 + 24) + 17, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0)
    func_000523b4(PANEL_ALPHA(panel, page));
    for (i = 0; i < count; ++i) {
        s8 *text = item_get_name((u8)select_unit(i) + 39);
        func_0004fe04((u8 *)(D_80219EE8 == i ? D_8021CA38 : D_8021CA40));
        func_0004ef34(text, left + 26, top + ROW_PIXEL(i, 25));
    }
    func_0004fe04((u8 *)D_8021CA48);
    badge_origin_y = -28;
    images = D_8021C1E0;
    for (i = 0; i < count; ++i) {
        s16 *alpha_slot = (s16 *)((u32)page * 2 + (u32)panel);
        unit = select_unit(i);
        if (D_801F1060[unit] == 0) {
            stage_map_load_palette_256((u32)D_801F3614);
            LOAD_STRIP(D_801F3614 + (unit * 256 + 0x2800), 0x0707F400, 0xF5480400, 0x3C03C)
            stage_map_draw_icon(left + 7, top + ROW_PIXEL(i, 24), 27);
            COMBAT_DRAW_PAIR(0xE7000000, 0)
        } else {
            stage_map_load_palette_16((u32)D_8021C4E8);
            LOAD_STRIP(images + unit * 128, 0x0703F800, 0xF5400200, 0x3C03C)
            stage_map_draw_icon(left + 7, top + ROW_PIXEL(i, 24), 27);
            COMBAT_DRAW_PAIR(0xE7000000, 0)
        }

        {
            s32 unit_index = unit;
            width = (168 - D_801F1060[unit_index]) / 168.0f * 47.0f;
            stage_map_load_palette_256((u32)(D_8021C510 + unit_index * 32));
        }
        LOAD_STRIP(D_8021C718, 0x070BF156, 0xF5480C00, 0xBC01C)
        ROW_RECT(left + 104, top + ROW_PIXEL(i, 29), left + (s16)(width + 104), top + ROW_PIXEL(i, 29) + 8)
        if (D_801F1060[unit] == 0) {
            if ((D_80218D90 != 0) & (D_80218D90 < 4)) {
                s32 opacity = -(D_8021C9A4_177ED0 >= 16);
                func_000523b4((int)((u8)opacity * alpha_slot[12] / 255.0f));
            }
            stage_map_load_palette_16((u32)D_8021C980_177ED0);
            LOAD_STRIP(D_8021C8A0_177ED0, 0x0706B2AB, 0xF5400600, 0xBC020)
            ROW_RECT(left + 110, top + (i * 17 - badge_origin_y), left + 146, top + (i * 17 - badge_origin_y) + 9)
            func_000523b4(alpha_slot[12]);
        }
    }
    D_8021C9A0_177ED0++;
    D_8021C9A0_177ED0 %= 8;
    if (D_8021C9A0_177ED0 < 4) {
        offset = D_8021C9A0_177ED0;
    } else {
        offset = 7 - D_8021C9A0_177ED0;
    }
    cursor_offset_x = -10;
    panel_draw_selection_cursor(left + (cursor_offset_x + offset), top + (s16)(D_80219EE8 * 17 + 27));
    if (++D_8021C9A4_177ED0 >= 49) {
        D_8021C9A4_177ED0 = 0;
    }
}
