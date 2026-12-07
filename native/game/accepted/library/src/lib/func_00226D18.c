#include "common/types.h"
#include "game/battle_image_record.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s16 digit, left, top, right, bottom;
} DigitRectangle;

extern void *func_001F0A9C(s32);
extern s32 func_00201E08(s32, s32, s32);
extern s32 D_801D06F8;

#define MAXIMUM(a, b) ((a) > (b) ? (a) : (b))
#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))
#define FIELD COMBAT_DRAW_FIELD
#define PAIR COMBAT_DRAW_PAIR
#define PRODUCT(coord, step) (((s16)(coord) * (s16)(step)) >> 7)
#define CLIP_TEX(coord, step) ((s16)(step) < 0 ? MAXIMUM(PRODUCT(coord, step), 0) : MINIMUM(PRODUCT(coord, step), 0))
#define QUARTER(v) ((s32)((u32)(v) * 4u))
#define PIXEL(v) MAXIMUM((s16)QUARTER(v), 0)

void func_00226D18(u8 *rectangles, s32 x, s32 y)
{
    BattleImageRecord *texture = func_001F0A9C(0x32284E);
    u32 i;
    if (D_801D06F8 != (s32)texture->data) {
        PAIR(0xFD100000, (u32)((u8 *)texture + (func_00201E08(0, texture->w, texture->h) + 8)));
        PAIR(0xE8000000, 0);
        PAIR(0xF5000100, 0x07000000);
        PAIR(0xE6000000, 0);
        PAIR(0xF0000000, 0x0703C000);
        PAIR(0xE7000000, 0);
        PAIR(0xFD500000, (u32)texture->data);
        PAIR(0xF5500000, 0x07080200);
        PAIR(0xE6000000, 0);
        PAIR(0xF3000000, 0x07000000 |
             FIELD(MINIMUM(((texture->w * texture->h + 3) >> 2) - 1, 2047), 12, 12) |
             FIELD((2048 + MAXIMUM(1, texture->w / 16) - 1) / MAXIMUM(1, texture->w / 16), 0, 12));
        PAIR(0xE7000000, 0);
        PAIR(0xF5400000 | FIELD(((texture->w >> 1) + 7) >> 3, 9, 9), 0x00080200);
        PAIR(0xF2000000, FIELD((texture->w - 1) * 4, 12, 12) | FIELD((texture->h - 1) * 4, 0, 12));
        D_801D06F8 = (s32)texture->data;
    }
    for (i = 0; i < 4; i++) {
        DigitRectangle *rect = &((DigitRectangle *)rectangles)[i];
        s32 ds, dt;
        if (rect->digit == -1) {
            break;
        }
        ds = 0x80000;
        if (rect->right != rect->left) {
            ds = 0x80000 / (rect->right - rect->left);
        }
        ds >>= 6;
        dt = 0xA0000;
        if (rect->bottom != rect->top) {
            dt = 0xA0000 / (rect->bottom - rect->top);
        }
        dt >>= 6;
        PAIR(0xE7000000, 0);
        PAIR(0xF2000000, FIELD((rect->digit * 32) | 28, 12, 12) | 40);
        PAIR(0xE7000000, 0);
        PAIR(0xE4000000 | FIELD(PIXEL((u16)rect->right + x), 12, 12) | FIELD(PIXEL((u16)rect->bottom + y), 0, 12),
             FIELD(PIXEL((u16)rect->left + x), 12, 12) | FIELD(PIXEL((u16)rect->top + y), 0, 12));
        PAIR(0xE1000000,
             FIELD(rect->digit * 256 - ((s16)QUARTER((u16)rect->left + x) < 0 ? CLIP_TEX(QUARTER((u16)rect->left + x), ds) : 0), 16, 16) |
             FIELD(0 - (QUARTER(y + rect->top) < 0 ? CLIP_TEX(QUARTER((s16)(rect->top + y)), dt) : 0), 0, 16));
        PAIR(0xF1000000, FIELD(ds, 16, 16) | FIELD(dt, 0, 16));
        PAIR(0xE7000000, 0);
    }
}
