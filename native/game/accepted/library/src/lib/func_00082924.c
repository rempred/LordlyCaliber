#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

#define COORD(p) (((u32)(p) * 4) & 0xFFF)
#define ST(tile) (((u32)(tile)->s << 21) | (((u32)(tile)->t << 5) & 0xFFFF))
#define IMAGE(n) ((u32)(D_80197AF8->buffer04 + ((n) * 0xC00 + 0x1888)))

static inline void draw_flipped(s32 index, s32 x, s32 y)
{
    Loader79730Tile *rect = &D_801A6FB8[index];

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE5000000 | (COORD((s16)rect->height + x) << 12) | COORD((s16)rect->width + y),
                     (COORD(x) << 12) | COORD(y));
    COMBAT_DRAW_PAIR(0xE1000000, ST(rect));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_00082924(void)
{
    SpriteSequence *animation;
    s32 alpha;
    s32 frame;
    s32 tile;

    alpha = D_80197AF8->alpha;
    alpha += D_80197AF8->alphaStep;
    if (alpha >= 255) {
        alpha = 255;
        D_80197AF8->alphaStep = 0;
    } else if (alpha <= 0) {
        alpha = 0;
        D_80197AF8->alphaStep = 0;
    }
    D_80197AF8->alpha = alpha;
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    animation = &D_80197AF8->frames[0];
    func_0006e660(animation);
    frame = animation->frame >> 1;
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07040000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x40000);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    func_0007e7ac(152, 33, (animation->frame & 1) + 13);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame + 2));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    func_0007e7ac(152, 179, (animation->frame & 1) + 13);
    animation = &D_80197AF8->frames[1];
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0006e660(animation);
    frame = animation->frame >> 1;
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07040000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x40000);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    draw_flipped((animation->frame & 1) + 15, 33, 108);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD180000, IMAGE(frame + 2));
    COMBAT_DRAW_PAIR(0xF5180000, 0x07040000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x40000);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C05C);
    draw_flipped((animation->frame & 1) + 15, 263, 108);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, -1);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
