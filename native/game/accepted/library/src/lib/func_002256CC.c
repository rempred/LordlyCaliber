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

extern u16 D_801E63B0[][4];
extern u16 D_801E6310[][4];

void func_002256CC(u16 command, void *effect_data, void *animation_data)
{
#define effect ((EffectState *)effect_data)
#define anim ((RectangleAnimation *)animation_data)
    s32 initial;
    s32 index;
    s32 finished;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        for (initial = 0; (u32)initial < 5; initial++) {
            anim->rectangles[initial].kind = -1;
        }
        for (initial = 0; initial < 4; initial++) {
            anim->rectangles[initial].top = D_801E63B0[initial][0];
            anim->rectangles[initial].bottom = D_801E63B0[initial][1];
            anim->rectangles[initial].tex_top = D_801E63B0[initial][2];
            anim->rectangles[initial].tex_bottom = D_801E63B0[initial][3];
        }
        anim->count = 1;
        break;
    case 0x80:
        index = 0;
        finished = 0;
        for (; index < 4; index++) {
            if (anim->frame[index] >= 20) {
                finished++;
                continue;
            }
            anim->rectangles[index].kind = 11;
            if (index & 1) {
                anim->rectangles[index].left = D_801E6310[anim->frame[index]][0];
                anim->rectangles[index].right = D_801E6310[anim->frame[index]][1];
                anim->rectangles[index].tex_left = 0;
                anim->rectangles[index].tex_right = anim->rectangles[index].right - anim->rectangles[index].left;
            } else {
                u16 right;
                anim->rectangles[index].left = D_801E6310[anim->frame[index]][2];
                right = D_801E6310[anim->frame[index]][3];
                anim->rectangles[index].tex_right = 56;
                anim->rectangles[index].right = right;
                anim->rectangles[index].tex_left = 56 - (anim->rectangles[index].right - anim->rectangles[index].left);
            }
            anim->frame[index]++;
        }
        if (finished == 4) {
            anim->count = 16;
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
