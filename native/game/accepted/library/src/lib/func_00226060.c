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
    s32 kind, x, y;
    float scale_x, scale_y;
    u8 pad14[0x14];
    u32 frame, digit_frame;
    DigitRectangle rect[4];
    s16 count, alpha;
} ScaledDigits;
typedef struct { float x, y; } DigitScale;
extern DigitScale D_801E6438[];

void func_00226060(u16 command, void *effect_data, void *animation_data)
{
#define effect ((NumberEffect *)effect_data)
#define anim ((ScaledDigits *)animation_data)
    u8 digits[5];
    int i, left;
    switch (command) {
    case 0:
        bzero(anim, sizeof(*anim));
        clear_digits(anim->rect);
        anim->count = split_digits(effect->value, digits);
        for (i = 0; i < anim->count; i++) {
            anim->rect[i].digit = digits[i];
            left = i * 7 - anim->count * 7 / 2;
            anim->rect[i].left = left;
            anim->rect[i].right = left + 8;
            anim->rect[i].top = -9;
            anim->rect[i].bottom = 1;
            anim->rect[i].left *= D_801E6438[0].x;
            anim->rect[i].right *= D_801E6438[0].x;
            anim->rect[i].top *= D_801E6438[0].y;
            anim->rect[i].bottom *= D_801E6438[0].y;
        }
        anim->kind = 17;
        anim->x = 0;
        anim->y = 5;
        anim->scale_x = anim->scale_y = 0.0f;
        anim->frame = anim->digit_frame = 0;
        anim->alpha = 255;
        break;
    case 0x80:
        for (i = 0; i < anim->count; i++) {
            anim->rect[i].left = i * 7 - anim->count * 7 / 2;
            anim->rect[i].right = anim->rect[i].left + 8;
            anim->rect[i].top = -9;
            anim->rect[i].bottom = 1;
            anim->rect[i].left *= D_801E6438[anim->digit_frame].x;
            anim->rect[i].right *= D_801E6438[anim->digit_frame].x;
            anim->rect[i].top *= D_801E6438[anim->digit_frame].y;
            anim->rect[i].bottom *= D_801E6438[anim->digit_frame].y;
        }
        if (++anim->digit_frame >= 10) {
            effect->phase = 0x81;
            anim->frame = anim->digit_frame = 0;
        }
        break;
    case 0x81:
        anim->scale_x = D_801E6438[anim->frame].x;
        anim->scale_y = D_801E6438[anim->frame].y;
        if (++anim->frame >= 10) {
            effect->phase = 0x82;
            anim->frame = 0;
        }
        break;
    case 0x82:
        if ((s32)anim->frame++ >= 11) {
            effect->phase = 0x83;
            anim->frame = anim->digit_frame = 0;
        }
        break;
    case 0x83:
        anim->alpha = 255 - (s32)(anim->frame * 255) / 10;
        if ((s32)++anim->frame >= 11) {
            effect->phase = 1;
        }
        break;
    }
}

#undef effect
#undef anim
