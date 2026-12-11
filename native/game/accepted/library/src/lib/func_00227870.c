#include "common/types.h"
#include "game/battle_image_record.h"
#include "game/combat_draw_commands.h"

extern void *func_001F0A9C(s32);
extern s32 func_00201E08(s32, s32, s32);
extern u32 func_00201E38(s32, u32);
extern s32 D_801D06F8;

#define MAXIMUM(a, b) ((a) > (b) ? (a) : (b))
#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))
#define FIELD COMBAT_DRAW_FIELD
#define PAIR COMBAT_DRAW_PAIR
#define PRODUCT(coord, step) (((s16)(coord) * (s16)(step)) >> 7)
#define CLIP_TEX(coord, step) ((s16)(step) < 0 ? MAXIMUM(PRODUCT(coord, step), 0) : MINIMUM(PRODUCT(coord, step), 0))
#define QUARTER(v) ((s32)((u32)(v) * 4u))
#define PIXEL(v) MAXIMUM((s16)QUARTER(v), 0)

typedef struct {
    s32 image;
    s8 left, top, right, bottom;
    s8 s0, t0, s1, t1;
} TextureRectangle;

#define RECTANGLE_AT(p) ((TextureRectangle *)(p))

void func_00227870(u8 *data, s32 x, s32 y)
{
    BattleImageRecord *texture;
    u8 *pixels;
    float scale_s, scale_t;
    s32 horizontal, vertical;

    if (RECTANGLE_AT(data)->image == -1)
        return;
    horizontal = RECTANGLE_AT(data)->right - RECTANGLE_AT(data)->left;
    if (horizontal == 0)
        return;
    vertical = RECTANGLE_AT(data)->bottom - RECTANGLE_AT(data)->top;
    if (vertical == 0)
        return;
    scale_s = (float)(RECTANGLE_AT(data)->s1 - RECTANGLE_AT(data)->s0) / horizontal;
    scale_t = (float)(RECTANGLE_AT(data)->t1 - RECTANGLE_AT(data)->t0) / vertical;

    texture = func_001F0A9C(0x321B8C);
    pixels = (u8 *)texture + (func_00201E38(texture->siz, texture->w) *
                              ((u32)RECTANGLE_AT(data)->image << 3) + 8);
    if (D_801D06F8 != (s32)pixels) {
        PAIR(0xFD100000, (u32)((u8 *)texture + (func_00201E08(1, texture->w, texture->h) + 8)));
        PAIR(0xE8000000, 0);
        PAIR(0xF5000100, 0x07000000);
        PAIR(0xE6000000, 0);
        PAIR(0xF0000000, 0x073FC000);
        PAIR(0xE7000000, 0);
        PAIR(0xFD500000, (u32)pixels);
        PAIR(0xF5500000, 0x07080200);
        PAIR(0xE6000000, 0);
        PAIR(0xF3000000, 0x07000000 |
             FIELD(MINIMUM((texture->w * 4) - 1, 2047), 12, 12) |
             FIELD((2048 + MAXIMUM(1, texture->w / 8) - 1) / MAXIMUM(1, texture->w / 8), 0, 12));
        PAIR(0xE7000000, 0);
        PAIR(0xF5480000 | FIELD((texture->w + 7) >> 3, 9, 9), 0x00080200);
        PAIR(0xF2000000, FIELD((texture->w - 1) * 4, 12, 12) | 28);
        D_801D06F8 = (s32)pixels;
    }
    /* Reuse the span locals for the texture steps, with ten fractional bits. */
    horizontal = (s32)(scale_s * 1024.0f);
    vertical = (s32)(scale_t * 1024.0f);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    {
        /* Preserve the unsigned byte reads before signed coordinate arithmetic. */
        s32 right;
        s32 bottom;
        s32 left;
        s32 top;
        CombatDrawCommand *command = g_display_list_cursor++;
        right = (s8)*(volatile u8 *)&RECTANGLE_AT(data)->right;
        bottom = (s8)*(const volatile u8 *)&RECTANGLE_AT(data)->bottom;
        command->first = 0xE4000000 | FIELD(PIXEL(right + x), 12, 12) |
                         FIELD(PIXEL(bottom + y), 0, 12);
        left = (s8)*(volatile u8 *)&RECTANGLE_AT(data)->left;
        top = (s8)*(volatile u8 *)&RECTANGLE_AT(data)->top;
        command->second = FIELD(PIXEL(left + x), 12, 12) | FIELD(PIXEL(top + y), 0, 12);
    }
    PAIR(0xE1000000, FIELD(((u32)(s32)RECTANGLE_AT(data)->s0 << 5) - ((s16)QUARTER((u16)(RECTANGLE_AT(data)->left + x)) < 0 ? CLIP_TEX(QUARTER((s16)(RECTANGLE_AT(data)->left + x)), horizontal) : 0), 16, 16) |
         FIELD(RECTANGLE_AT(data)->t0 * 32 - (QUARTER(y + RECTANGLE_AT(data)->top) < 0 ? CLIP_TEX(QUARTER((s16)(RECTANGLE_AT(data)->top + y)), vertical) : 0), 0, 16));
    PAIR(0xF1000000, FIELD(horizontal, 16, 16) | FIELD(vertical, 0, 16));
    PAIR(0xE7000000, 0);
}
