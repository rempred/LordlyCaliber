#include "game/ovl08_sprite.h"

#define RECT_COORD(pixel) (((pixel) * 4) & (~(s16)((pixel) * 4) >> 31) & 0xFFC)

void func_0014D410(Ovl08Sprite *sprite)
{
    Ovl08Texture texture;
    s32 x, y;
    s16 left;
    s32 top, delta;
    u32 texture_s;
    CombatDrawCommand *origin;

    ovl08_sprite_setup(sprite, D_801FD740);
    x = sprite->transform->x + sprite->offset * sprite->transform->scale_x + 160.0f;
    y = 120.0f - (sprite->transform->y + (sprite->offset_y + 32.0f) * sprite->transform->scale_y);
    {

        texture.cursor = &g_display_list_cursor;
        texture.image = D_801F39A0 + 0x200;
        texture.format = 2;
        texture.size = 1;
        texture.width = 48;
        texture.height = 16;
        texture.palette = 0;
        texture.wrap_s = 2;
        texture.wrap_t = 2;
        texture.mask_s = 0;
        texture.mask_t = 0;
        texture.shift_s = 0;
        texture.shift_t = 0;
    }
    func_0014AB50(&texture);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        u32 right = RECT_COORD(x + 8) << 12;
        u32 bottom = RECT_COORD(y + 8) | 0xE4000000;
        u32 left, top;
        rect->first = right | bottom;
        left = RECT_COORD(x - 8) << 12;
        top = RECT_COORD(y - 8);
        rect->second = left | top;
    }
    origin = g_display_list_cursor++;
    origin->first = 0xE1000000;
    left = (x - 8) * 4;
    if (left < 0) {
        s32 dx = left * 8;
        texture_s = (u32)(1024 - (dx <= 0 ? dx : 0)) << 16;
    } else {
        texture_s = (u32)1024 << 16;
    }
    origin->second = texture_s;
    top = (y - 8) * 4;
    if (top < 0) {
        s32 dy = (s16)top * 8;
        origin->second = texture_s | (u16)(-(dy <= 0 ? dy : 0));
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
