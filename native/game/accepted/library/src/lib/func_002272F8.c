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

/* Subtracting the unsigned negation preserves KMC's ADDU operand order. */
#define ADD_OFFSET(origin, delta) ((u32)(origin) - (0u - (u32)(delta)))

typedef struct {
    s32 image, x, y;
    float scale_x, scale_y;
} ScaledRectangle;

#define RECTANGLE_AT(p) ((ScaledRectangle *)(p))

void func_002272F8(u8 *data, s32 x, s32 y)
{
    s32 vertical_value, center_x;
    BattleImageRecord *texture;
    u8 *pixels;
    s32 horizontal, vertical;
    float scaled_w, scaled_h, step_s, step_t;
    s32 half_width, half_height, top_offset;

    if (RECTANGLE_AT(data)->image == -1 || RECTANGLE_AT(data)->scale_x == 0.0f || RECTANGLE_AT(data)->scale_y == 0.0f)
        return;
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
        PAIR(0xF5500000, 0x07000000);
        PAIR(0xE6000000, 0);
        PAIR(0xF3000000, 0x07000000 |
             FIELD(MINIMUM((texture->w * 4) - 1, 2047), 12, 12) |
             FIELD((2048 + MAXIMUM(1, texture->w / 8) - 1) / MAXIMUM(1, texture->w / 8), 0, 12));
        PAIR(0xE7000000, 0);
        PAIR(0xF5480000 | FIELD((texture->w + 7) >> 3, 9, 9), 0);
        PAIR(0xF2000000, FIELD((texture->w - 1) * 4, 12, 12) | 28);
        D_801D06F8 = (s32)pixels;
    }
    /* KMC reuses the texture-width register when forming the vertical center. */
    vertical_value = texture->w;
    scaled_w = (float)vertical_value * RECTANGLE_AT(data)->scale_x;
    center_x = RECTANGLE_AT(data)->x;
    center_x = ADD_OFFSET(x, center_x);
    x = QUARTER(center_x);
    vertical_value = RECTANGLE_AT(data)->y;
    vertical_value = ADD_OFFSET(y, vertical_value);
    y = QUARTER(vertical_value);
    scaled_h = RECTANGLE_AT(data)->scale_y * 8.0f;
    scaled_w *= 4.0f;
    scaled_h *= 4.0f;
    horizontal = (s32)scaled_w;
    vertical = (s32)scaled_h;
    half_width = horizontal / 2;
    half_height = vertical / 2;
    top_offset = -half_height;
    step_s = 1024.0f / RECTANGLE_AT(data)->scale_x;
    step_t = 1024.0f / RECTANGLE_AT(data)->scale_y;
    /* Once the half extents are known, these locals carry the texture steps. */
    horizontal = (s32)step_s;
    vertical = (s32)step_t;
    PAIR(0xE7000000, 0);
    PAIR(0xE4000000 | FIELD(MAXIMUM((s16)(x + half_width), 0), 12, 12) |
         FIELD(MAXIMUM((s16)(y + half_height), 0), 0, 12),
         FIELD(MAXIMUM((s16)(x - half_width), 0), 12, 12) |
         FIELD(MAXIMUM((s16)(y + top_offset), 0), 0, 12));
    PAIR(0xE1000000, FIELD((s16)(x - half_width) < 0 ? -CLIP_TEX(x - half_width, horizontal) : 0, 16, 16) |
         FIELD(y + top_offset < 0 ? -CLIP_TEX(y + top_offset, vertical) : 0, 0, 16));
    PAIR(0xF1000000, FIELD(horizontal, 16, 16) | FIELD(vertical, 0, 16));
    PAIR(0xE7000000, 0);
}
