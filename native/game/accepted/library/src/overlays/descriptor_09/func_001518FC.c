#include "game/scenario_loader_draw.h"

extern u8 D_80213648[], D_802102D8[], D_80210348[];

static inline s32 clipped_texture_offset(s32 pixel)
{
    s32 delta = (s16)(pixel * 4) * 8;
    return delta < 0 ? delta : 0;
}

static inline u32 texture_origin_x(s32 left, s32 base)
{
    if ((s16)(left * 4) < 0) {
        return (u32)(base - clipped_texture_offset(left)) << 16;
    }
    return (u32)base << 16;
}

void func_001518FC(u8 movement, s32 x, s32 y)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    func_001520E0(D_801F36C0 + 0x80, D_801F0B90 + 0x5D0, 16, 12, 2);
    func_00151F40(x, y, 0x49);
    if (movement != 255) {
        CombatDrawCommand *rect, *origin, *scale;
        u8 column, row;
        u32 texture_s;
        s16 texture_t;
        u32 high;

        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        func_001520E0(D_802102D8, D_80210348, 64, 36, 2);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        rect = g_display_list_cursor++;
        rect->first = 0xE4000000 |
            (((u32)CLIP_PIXEL(x + 27) & 0xFFF) << 12) |
            ((u32)CLIP_PIXEL(y + 12) & 0xFFF);
        rect->second = (((u32)CLIP_PIXEL(x + 10) & 0xFFF) << 12) |
            ((u32)CLIP_PIXEL(y) & 0xFFF);
        origin = g_display_list_cursor++;
        origin->first = 0xE1000000;
        row = movement / 3U;
        /* KMC barrier: preserve the clip-mask and divide-by-three instruction order. */
        do {
            texture_t = row * 12 * 32;
        } while (0);
        column = movement % 3U;
        texture_s = (column * 17U * 1024U) >> 5;
        high = texture_origin_x(x + 10, texture_s);
        origin->second = high |
            (u16)(y * 4 < 0 ? texture_t - clipped_texture_offset(y) : texture_t);
        scale = g_display_list_cursor++;
        scale->first = 0xF1000000;
        scale->second = 0x04000400;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
