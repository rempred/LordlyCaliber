#include "game/ovl08_matrix_sprite.h"

extern CombatDrawCommand D_801FD280[], D_801FD328[], D_801FD3D0[], D_801FD3E8[];

extern u8 *D_801F0B54, *D_801F4010;
extern CombatDrawCommand D_801FD6F8[];

typedef struct MapIndicator {
    Ovl08SpriteBase base;
    u8 alpha, palette, frame;
} MapIndicator;

#define RECT_COORD(pixel) (((pixel) * 4) & (~(s16)((pixel) * 4) >> 31) & 0xFFC)

static __inline__ void draw_indicator(MapIndicator *sprite)
{
    s32 x, y, palette_offset, digit;
    if (!sprite->alpha)
        return;
    ovl08_select_list(D_801FD6F8);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | sprite->alpha);
    ovl08_depth(&sprite->base);
    x = sprite->base.transform->x + 160;
    y = 120 - (sprite->base.transform->y + sprite->base.transform->scale_y * 34);
    if (!sprite->palette) {
        palette_offset = 0;
        digit = sprite->frame - 1;
    } else {
        palette_offset = 32;
        digit = sprite->frame - 10;
    }
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801F0B54 + palette_offset));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801F4010 + palette_offset));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000110, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (!func_00145E04((s32)(D_801F0B54 + 64))) {
        Ovl08Texture texture;
        texture.cursor = &g_display_list_cursor;
        texture.image = D_801F0B54 + 64;
        texture.format = 2;
        texture.size = 1;
        texture.width = 16;
        texture.height = 24;
        texture.palette = 0;
        texture.wrap_s = 2;
        texture.wrap_t = 2;
        texture.mask_s = 0;
        texture.mask_t = 0;
        texture.shift_s = 0;
        texture.shift_t = 0;
        func_0014AB50(&texture);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F4010 + 64));
        COMBAT_DRAW_PAIR(0xF5500080, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF156);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480C80, 0x01180200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x010BC01C);
        func_00145DF8((s32)(D_801F0B54 + 64));
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 9) << 12;
        u32 bottom = RECT_COORD(y + 12) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x - 7) << 12;
        top = RECT_COORD(y - 12);
        rect->second = left | top;
    }
    {
        CombatDrawCommand *origin = g_display_list_cursor++;
        s16 left;
        s32 top;
        u32 texture_s;
        origin->first = 0xE1000000;
        left = (x - 7) * 4;
        if (left < 0) {
            s32 dx = left * 8;
            texture_s = (u32)(0 - (dx <= 0 ? dx : 0)) << 16;
        } else {
            texture_s = 0;
        }
        origin->second = texture_s;
        top = (y - 12) * 4;
        if (top < 0) {
            s32 dy = (s16)top * 8;
            origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
        }
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 4) << 12;
        u32 bottom = RECT_COORD(y + 1) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x - 4) << 12;
        top = RECT_COORD(y - 7) | 0x01000000;
        rect->second = left | top;
    }
    {
        CombatDrawCommand *origin = g_display_list_cursor++;
        s16 left;
        s32 top;
        u32 texture_s;
        s32 start_s = digit * 256;
        origin->first = 0xE1000000;
        left = (x - 4) * 4;
        if (left < 0) {
            s32 dx = left * 8;
            texture_s = (u32)(start_s - (dx <= 0 ? dx : 0)) << 16;
        } else {
            u32 coordinate = (u16)start_s;
            texture_s = coordinate << 16;
        }
        origin->second = texture_s;
        top = (y - 7) * 4;
        if (top < 0) {
            s32 dy = (s16)top * 8;
            origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
        }
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_0014C59C(void *opaque)
{
    draw_indicator(opaque);
}
