#include "common/types.h"

extern void bzero(void *, u32);

typedef struct {
    s32 kind;
    u8 left, top, right, bottom;
    u8 tex_left, tex_top, tex_right, tex_bottom;
} EffectRectangle;

typedef struct {
    EffectRectangle rectangles[5];
    u16 frame[5];
    s32 count;
} RectangleAnimation;

typedef struct {
    u8 pad00[0x20];
    u16 phase;
} EffectState;

extern s16 D_801E6130[];

void func_002254F8(u16 command, void *effect_data, void *animation_data)
{
#define effect ((EffectState *)effect_data)
#define anim ((RectangleAnimation *)animation_data)
    u32 initial;
    s32 index;
    s32 finished;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        for (initial = 0; initial < 5; initial++) {
            anim->rectangles[initial].kind = -1;
            anim->rectangles[initial].tex_left = 4 + initial * 10;
            anim->rectangles[initial].tex_top = 0;
            anim->rectangles[initial].tex_right = 14 + initial * 10;
            anim->rectangles[initial].tex_bottom = 8;
        }
        anim->count = 1;
        break;
    case 0x80:
        for (index = 0; index < anim->count; index++) {
            if (anim->frame[index] < 14) {
                anim->rectangles[index].kind = 4;
                anim->rectangles[index].left = index * 10 - 24;
                anim->rectangles[index].right = index * 10 - 14;
                anim->rectangles[index].top = D_801E6130[anim->frame[index]] - 4;
                anim->rectangles[index].bottom = D_801E6130[anim->frame[index]] + 4;
                anim->frame[index]++;
                if ((u32)index < 4 && anim->frame[index] >= 4) {
                    anim->count = index + 2;
                }
            }
        }
        finished = 0;
        for (index = 0; index < anim->count; index++) {
            finished += anim->frame[index] == 14;
        }
        if (finished == anim->count) {
            anim->count = 10;
            effect->phase = 0x8A;
        }
        break;
    case 0x8A:
        if (--anim->count < 0) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim
