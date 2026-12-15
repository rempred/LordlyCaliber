/*
 * Draw a map fade as horizontal bands of one color.
 * func_000F0F64 varies alpha through the upper half of the rectangle
 * and fills the remaining rows with the ending alpha.
 */
#include "common/types.h"
#include "game/combat_draw_commands.h"

static inline u32 pack_rect_corner(s32 x, s32 y)
{
    return ((x * 4u & 0xFFF) << 12) | (y * 4u & 0xFFF);
}

static inline void draw_band_rect(u8 red, u8 green, u8 blue, u32 alpha, u16 left, s32 top,
                                  u16 right, s32 bottom)
{
    COMBAT_DRAW_PAIR(0xFA000000, ((u32)red << 24) | ((u32)green << 16) | ((u32)blue << 8) |
                                     (alpha & 0xFF));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | ((right * 4u & 0xFFF) << 12) | (bottom * 4u & 0xFFF),
                     pack_rect_corner(left, top));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static inline void draw_gradient_band(u8 red, u8 green, u8 blue, u8 start_alpha, u32 alpha_step,
                                      u16 left, s32 top, u16 right, s32 bottom)
{
    COMBAT_DRAW_PAIR(0xFA000000, ((u32)red << 24) | ((u32)green << 16) | ((u32)blue << 8) |
                                     ((start_alpha - alpha_step) & 0xFF));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | ((right * 4u & 0xFFF) << 12) | (bottom * 4u & 0xFFF),
                     pack_rect_corner(left, top));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static inline u32 compute_band_bottom(u32 top, u32 band, u32 rows, u32 bands)
{
    u32 offset = (band + 1) * rows / bands;
    return offset + top;
}

void func_000F0F64(u8 red, u8 green, u8 blue, u8 start_alpha, u8 in_end_alpha, u16 in_left,
                   u16 in_top, u16 in_right, u16 in_bottom)
{
    s32 end_x;
    s32 y;
    u16 left;
    u8 end_alpha;
    u32 levels;
    u32 bands;
    u32 band;
    s32 origin_y;
    s32 end_y;
    u16 mid_y;

    end_x = in_right;
    ++in_bottom;
    end_y = in_bottom;
    origin_y = in_top;
    end_alpha = in_end_alpha;
    left = in_left;
    mid_y = ((u32)in_top + end_y) >> 1;
    end_x++;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD9000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504340);

    if (end_x > 320) {
        end_x = 320;
    }

    if ((s32)end_alpha - (s32)start_alpha > 0) {
        levels = (s32)end_alpha - (s32)start_alpha + 1;
    } else {
        levels = (s32)start_alpha - (s32)end_alpha + 1;
    }

    bands = levels;
    if (bands > 240) {
        bands = 240;
    }

    y = (u16)origin_y;
    for (band = 0; band < bands; band++) {
        u32 next_y = compute_band_bottom((u16)origin_y, band, (u32)mid_y - (u16)origin_y + 1U, bands);
        draw_gradient_band(red, green, blue, start_alpha, levels * band / bands, left, y, end_x,
                           next_y);
        y = next_y;
    }

    draw_band_rect(red, green, blue, end_alpha, left, y, end_x, end_y);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
