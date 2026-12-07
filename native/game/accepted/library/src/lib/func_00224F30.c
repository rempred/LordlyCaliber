#include "common/types.h"

extern void bzero(void *, u32);
extern u32 D_801E603C[4];

typedef struct {
    u8 prefix[0x10];
    u32 value;
    u8 pad14[0xC];
    u16 phase;
} NumberEffect;

typedef struct {
    s16 digit, left, top, right, bottom;
} DigitRectangle;

static __inline__ void clear_digits(DigitRectangle *rectangles)
{
    u32 i;
    bzero(rectangles, 4 * sizeof(*rectangles));
    for (i = 0; i < 4; i++) {
        rectangles[i].digit = -1;
    }
}

static __inline__ int split_digits(u32 value, u8 *digits)
{
    u32 place;
    int count;
    int started;
    if (!value) {
        digits[0] = 0;
        digits[1] = 0xFF;
        return 1;
    }
    place = 0;
    count = 0;
    started = 0;
    for (; place < 4; place++) {
        u32 digit = value / D_801E603C[place];
        if (started || digit) {
            digits[count++] = digit;
            value -= digit * D_801E603C[place];
            started = 1;
        }
    }
    digits[count] = 0xFF;
    return count;
}

typedef struct {
    s16 left;
    DigitRectangle rect[4];
    s16 visible, timer, count;
    u8 digits[5], frames[4];
} DigitReveal;
extern s16 D_801E604C[][4];

void func_00224F30(u16 command, void *effect_data, void *animation_data)
{
#define effect ((NumberEffect *)effect_data)
#define anim ((DigitReveal *)animation_data)
    int i, x, finished;
    DigitRectangle *rect;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        clear_digits(anim->rect);
        anim->count = split_digits(effect->value, anim->digits);
        anim->left = anim->count * -7 / 2;
        break;
    case 0x80:
        if (!anim->count) {
            effect->phase = 0xE4;
            break;
        }
        effect->phase = 0x81;
        /* Fall through to the first digit. */
    case 0x81:
        if (!anim->timer) {
            if (anim->visible < anim->count) {
                rect = &anim->rect[anim->visible];
                rect->digit = anim->digits[anim->visible];
                anim->visible++;
            }
            anim->timer = 3;
        }
        x = anim->left;
        finished = 0;
        for (i = 0; i < anim->count; i++) {
            rect = &anim->rect[i];
            if (rect->digit != -1) {
                if (anim->frames[i] < 6) {
                    rect->left = D_801E604C[anim->frames[i]][0] + x;
                    rect->top = D_801E604C[anim->frames[i]][1];
                    rect->right = D_801E604C[anim->frames[i]][2] + x + 1;
                    rect->bottom = D_801E604C[anim->frames[i]][3];
                    anim->frames[i]++;
                } else {
                    finished++;
                }
                x += 7;
            }
        }
        anim->timer--;
        if (finished == anim->count) {
            effect->phase = 0x8A;
            anim->timer = 10;
        }
        break;
    case 0x8A:
        if (!--anim->timer) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim
