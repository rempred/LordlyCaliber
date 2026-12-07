#include "game/ovl08_matrix_sprite.h"

typedef struct Ovl08ImageSprite {
    Ovl08SpriteBase base;
    float x, y;
    Ovl08Image *image;
    u8 alpha;
} Ovl08ImageSprite;

void func_0014C354(Ovl08ImageSprite *sprite)
{
    if (sprite->alpha) {
        ovl08_transform(&sprite->base);
        guTranslate(D_801FDA64, sprite->x, sprite->y, 0);
        COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
        ovl08_select_list(D_801FD6A8);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | sprite->alpha);
        ovl08_depth(&sprite->base);
        if (!func_00145E04((s32)sprite->image)) {
            Ovl08Texture texture;
            ovl08_prepare_image(&texture, sprite->image, 5);
            func_0014AB50(&texture);
            func_00145DF8((s32)sprite->image);
        }
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD598);
    }
}
