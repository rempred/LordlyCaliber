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
    DigitRectangle rect[4];
    s16 count, frame, timer, offsets[4];
} DigitMotion;
extern s16 D_801E607C[][4], D_801E60CC[];

void func_00225214(u16 command, void *effect_data, void *animation_data)
{
#define effect ((NumberEffect *)effect_data)
#define anim ((DigitMotion *)animation_data)
    u8 digits[5];
    int i, x, y;
    DigitRectangle *rect;
    int slot, left;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        clear_digits(anim->rect);
        anim->count = split_digits(effect->value, digits);
        left = anim->count * -7 / 2;
        for (slot = 0; slot < anim->count; slot++) {
            anim->rect[slot].digit = digits[slot];
            anim->offsets[slot] = left;
            left += 7;
        }
        break;
    case 0x80:
        if (!anim->count) {
            effect->phase = 0xE4;
            break;
        }
        effect->phase = 0x81;
        /* Fall through to the first frame. */
    case 0x81:
        for (i = 0; i < anim->count; i++) {
            rect = &anim->rect[i];
            x = anim->offsets[i] * anim->frame / 9;
            y = D_801E60CC[anim->frame];
            rect->left = D_801E607C[anim->frame][0] + x;
            rect->top = D_801E607C[anim->frame][1] + y;
            rect->right = D_801E607C[anim->frame][2] + x + 1;
            rect->bottom = D_801E607C[anim->frame][3] + y;
        }
        if ((u16)++anim->frame >= 10) {
            anim->timer = 20;
            effect->phase = 0x8A;
        }
        break;
    case 0x8A:
        if (--anim->timer < 0) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim
