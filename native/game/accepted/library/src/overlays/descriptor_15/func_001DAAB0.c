#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 *image;
    u8 *palette;
} PanelTextures;

u8 func_00042c30(void);
#define TEXTURES ((PanelTextures *)((u8 *)g_panel_list + 0xC8))
#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)
/* Clipping advances the texture origin in units of 1/32 texel. */
#define ADJUST(pixel, delta) (((s16)SCALED(pixel) * (s16)(delta)) >> 7)
#define CORRECTION(pixel, delta) ((s16)(delta) < 0 ? NONNEGATIVE(ADJUST(pixel, delta)) : NONPOSITIVE(ADJUST(pixel, delta)))

/* The texture S test uses a signed halfword. The T test uses the full shifted coordinate. */
#define DRAW_RECT(left, top, right, bottom, texture_s) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)((texture_s) - ((s16)SCALED(left) < 0 ? CORRECTION(left, -DELTA) : 0)) << 16) | \
         (u16)(SCALED(top) < 0 ? -CORRECTION(top, DELTA) : 0)); \
    EMIT(0xF1000000, (0xFFFF0000u << step_shift) | (u16)DELTA); \
    SYNC(); \
}

void func_001DAAB0(s32 x, s32 y)
{
    s32 coord_shift = func_00042c30() ? 3 : 2;
    s32 step_shift = func_00042c30() ? 9 : 10;
    SYNC();
    EMIT(0xFD100000, (u32)(TEXTURES->palette + 0x80));
    EMIT(0xE8000000, 0);
    EMIT(0xF5000100, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF0000000, 0x0703C000);
    SYNC();
    EMIT(0xE3001001, 0x8000);
    EMIT(0xD7000002, 0x80008000);
    EMIT(0xFD500000, (u32)(TEXTURES->image + 0xAC0));
    EMIT(0xF5500000, 0x07000140);
    EMIT(0xE6000000, 0);
    EMIT(0xF3000000, 0x0702F800);
    SYNC();
    EMIT(0xF5400200, 0x00000140);
    EMIT(0xF2000000, 0x0003C02C);
    DRAW_RECT(x + 3, y, x + 19, y + 12, 0);
}
