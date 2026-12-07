#include "game/ovl08_matrix_sprite.h"

extern CombatDrawCommand D_801FD280[], D_801FD328[], D_801FD3D0[], D_801FD3E8[];

typedef struct {
    Ovl08SpriteBase base;
    u16 *colors;
    u8 *indices;
    u8 list, flags, size, red, green, blue, alpha;
    float scale_x, scale_y, angle;
} MapFrameSprite;

extern CombatDrawCommand *D_801FD540[];
extern void func_00028900(float matrix[4][4], float angle, float x, float y, float z);
extern void guMtxCatF(float a[4][4], float b[4][4], float result[4][4]);

void func_0014B0A8(void *object)
{
    MapFrameSprite *sprite = object;
    float rotation[4][4], scale[4][4];
    s32 depth;
    if (sprite->list != 2 && !sprite->alpha)
        return;
    if (!func_00145DE4((s32)D_801FD540[sprite->list])) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD540[sprite->list]);
        func_00145DD8((s32)D_801FD540[sprite->list]);
    }
    COMBAT_DRAW_PAIR(0xFA000000,
                     (u32)sprite->red << 24 | sprite->green << 16 | sprite->blue << 8 | sprite->alpha);
    ovl08_transform(&sprite->base);
    func_00028900(rotation, sprite->angle, 0, 1, 0);
    guScaleF(scale, sprite->scale_x, sprite->scale_y, 1);
    guMtxCatF(scale, rotation, rotation);
    guMtxF2L(rotation, D_801FDA64);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801FDA64++);
    depth = 0;
    if (D_801FDA5A) {
        u32 bits = sprite->flags & 4;
        depth = bits == 0;
    }
    func_00145E18(depth);
    if (D_801FDA5A && !(sprite->flags & 4)) {
        COMBAT_DRAW_PAIR(0xEE000000, (u32)sprite->base.transform->depth << 16);
    }
    switch (sprite->size) {
    case 0:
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
        if (sprite->flags & 1) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD328);
        } else {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD280);
        }
        break;
    case 1:
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xFD10002F, (u32)sprite->colors);
        COMBAT_DRAW_PAIR(0xF5101800, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000000, 0x070BC050);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5101800, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC050);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xFD880017, (u32)sprite->indices);
        COMBAT_DRAW_PAIR(0xF5880700, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000000, 0x0705E050);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5800700, 0x01080200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x010BC050);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD3D0);
        COMBAT_DRAW_PAIR(0xFD10002F, (u32)sprite->colors);
        COMBAT_DRAW_PAIR(0xF5101800, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000050, 0x070BC09C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5101800, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000050, 0xBC09C);
        COMBAT_DRAW_PAIR(0xFD880017, (u32)sprite->indices);
        COMBAT_DRAW_PAIR(0xF5880700, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000050, 0x0705E09C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5800700, 0x01080200);
        COMBAT_DRAW_PAIR(0xF2000050, 0x010BC09C);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801FD3E8);
        break;
    }
    func_00145DF8(0);
}
