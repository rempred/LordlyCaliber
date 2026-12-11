#include "game/ovl08_matrix_sprite.h"

extern u8 *D_80214A6C, *D_80214EAC;

void func_0014DB78(Ovl08FadeSprite *sprite)
{
    if (sprite->alpha) {
        ovl08_select_list(D_801FD658);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | sprite->alpha);
        ovl08_depth(&sprite->base);
        ovl08_transform(&sprite->base);
        guTranslate(D_801FDA64, 0, sprite->offset_y + 24.0f, 0);
        COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_80214EAC + sprite->palette * 32));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            Ovl08Texture texture;
            texture.cursor = &g_display_list_cursor;
            texture.image = D_80214A6C + sprite->frame * 512;
            texture.format = 2;
            texture.size = 0;
            texture.height = texture.width = 32;
            texture.palette = 0;
            texture.wrap_t = texture.wrap_s = 2;
            texture.mask_t = texture.mask_s = 0;
            texture.shift_t = texture.shift_s = 0;
            func_0014AB50(&texture);
        }
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD878);
        func_00145DF8(0);
    }
}
