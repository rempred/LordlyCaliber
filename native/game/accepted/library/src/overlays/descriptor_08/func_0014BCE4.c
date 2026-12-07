#include "game/ovl08_matrix_sprite.h"

typedef struct Ovl08ScaledSprite {
    Ovl08SpriteBase base;
    Ovl08Image *image;
    void *palette;
    float x, y, scale_x, scale_y;
} Ovl08ScaledSprite;

void func_0014BCE4(Ovl08ScaledSprite *sprite)
{
    float matrix[4][4];
    if (sprite->scale_x == 0.0f || sprite->scale_y == 0.0f)
        return;
    ovl08_select_list(D_801FD5B0);
    ovl08_transform(&sprite->base);
    guScaleF(matrix, sprite->scale_x, sprite->scale_y, 1.0f);
    matrix[3][0] = sprite->x;
    matrix[3][1] = sprite->y;
    matrix[3][2] = 0;
    guMtxF2L(matrix, D_801FDA64);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
    ovl08_depth(&sprite->base);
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
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD598);
}
