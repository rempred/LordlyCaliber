#include "game/ovl08_matrix_sprite.h"

typedef struct Ovl08TileSprite {
    Ovl08SpriteBase base;
    u8 frame;
} Ovl08TileSprite;

void func_0014D7F0(Ovl08TileSprite *sprite)
{
    if (sprite->frame) {
        s32 offset, upper, lower;
        ovl08_sprite_setup((Ovl08Sprite *)sprite, D_801FD7E8);
        ovl08_transform(&sprite->base);
        guTranslate(D_801FDA64, 0, 32.0f, 0);
        COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
        offset = (sprite->frame - 1) * 16;
        COMBAT_DRAW_PAIR(0xFD48002F, (u32)(D_801F39A0 + 0x200));
        COMBAT_DRAW_PAIR(0xF5480C00, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        upper = ((offset + 16) * 4) & 0xFFF;
        lower = ((offset + 31) * 4) & 0xFFF;
        COMBAT_DRAW_PAIR(0xF4000000 | upper, 0x070BC000 | lower);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480C00, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000 | upper, 0xBC000 | lower);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC03C);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD7D0);
    }
}
