#include "game/ovl08_matrix_sprite.h"

extern CombatDrawCommand D_801FD280[], D_801FD328[], D_801FD3D0[], D_801FD3E8[];

typedef struct MapOverlaySprite {
    Ovl08SpriteBase base;
    u16 *colors;
    u8 *indices;
    u8 list, red, green, blue, alpha;
    float scale_x, scale_y, angle;
} MapOverlaySprite;

extern CombatDrawCommand *D_801FD550[];
extern void guScale(void *matrix, float x, float y, float z);

void func_0014B8D0(MapOverlaySprite *sprite)
{
    if (!sprite->alpha || sprite->scale_x == 0 || sprite->scale_y == 0)
        return;
    if (!func_00145DE4((s32)D_801FD550[sprite->list])) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD550[sprite->list]);
        func_00145DD8((s32)D_801FD550[sprite->list]);
    }
    COMBAT_DRAW_PAIR(0xFA000000,
                     (u32)sprite->red << 24 | sprite->green << 16 | sprite->blue << 8 | sprite->alpha);
    ovl08_transform(&sprite->base);
    guScale(D_801FDA64, sprite->scale_x, sprite->scale_y, 1);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
    ovl08_depth(&sprite->base);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)sprite->colors);
    COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5101000, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xFD900000, (u32)sprite->indices);
    COMBAT_DRAW_PAIR(0xF5900100, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5800500, 0x01080200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0107C07C);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD280);
    func_00145DF8(0);
}
