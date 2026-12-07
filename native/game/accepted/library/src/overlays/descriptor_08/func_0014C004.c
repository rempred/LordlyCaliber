#include "game/ovl08_matrix_sprite.h"

void func_0014C004(Ovl08PointSprite *sprite)
{
    u32 index;
    ovl08_select_list(D_801FD658);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(sprite->palette));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (!func_00145E04((s32)sprite->image)) {
        Ovl08Texture texture;
        ovl08_prepare_image(&texture, sprite->image, 4);
        func_0014AB50(&texture);
        func_00145DF8((s32)sprite->image);
    }
    ovl08_transform(&sprite->base);
    ovl08_depth(&sprite->base);
    for (index = 0; index < 8; index++) {
        Ovl08PointSprite *base = (Ovl08PointSprite *)((u32)sprite + index * sizeof(Ovl08SpritePoint));
        Ovl08SpritePoint *point = base->points;
        if (point->alpha) {
            COMBAT_DRAW_PAIR(0xFA000000, point->alpha);
            guTranslate(D_801FDA64, point->x, point->y, 0);
            COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801FDA64++);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD640);
            COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        }
    }
}
