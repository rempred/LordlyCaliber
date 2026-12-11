#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 *image;
    u8 *palette;
} PanelTextures;


#define TEXTURES ((PanelTextures *)((u8 *)g_panel_list + 0xC8))
#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)

#define LOAD_TILE(address, flags) { \
    EMIT(0xFD500000, (u32)(address)); \
    EMIT(0xF5500000, 0x07000000 | (flags)); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF3000000, 0x0701F800); \
    SYNC(); \
    EMIT(0xF5400200, (flags)); \
    EMIT(0xF2000000, 0x0003C01C); \
}

#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)
/* Clipping advances the texture origin in units of 1/32 texel. */
#define ADJUST(pixel) (((s16)SCALED(pixel) * (s16)DELTA) >> 7)
#define CORRECTION(pixel) ((s16)DELTA < 0 ? NONNEGATIVE(ADJUST(pixel)) : NONPOSITIVE(ADJUST(pixel)))

/* The texture S test uses a signed halfword. The T test uses the full shifted coordinate. */
#define DRAW_RECT(left, top, right, bottom, texture_s) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)((texture_s) - ((s16)SCALED(left) < 0 ? CORRECTION(left) : 0)) << 16) | \
         (u16)(SCALED(top) < 0 ? -CORRECTION(top) : 0)); \
    EMIT(0xF1000000, ((u32)(u16)DELTA << 16) | (u16)DELTA); \
    SYNC(); \
}

void func_00293ABC(s32 left, s32 top, s32 right, s32 bottom) {
    u8 *image = TEXTURES->image + 0x900;
    u8 *palette = TEXTURES->palette + 0x40;
    s32 coord_shift = 2;
    s32 step_shift = 10;

    EMIT(0xE3000C00, 0);
    SYNC();
    EMIT(0xFD100000, (u32)palette);
    EMIT(0xE8000000, 0);
    EMIT(0xF5000100, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF0000000, 0x0703C000);
    SYNC();
    LOAD_TILE(image, 0x8C240);
    DRAW_RECT(left - 4u, top - 4u, right, top + 4u, 256);
    DRAW_RECT(left - 4u, top - 4u, left + 4u, bottom, 256);
    LOAD_TILE(image + 0x40, 0x8C040);
    DRAW_RECT(right - 4u, top - 4u, right + 4u, bottom, 256);
    LOAD_TILE(image + 0xC0, 0xC240);
    DRAW_RECT(left - 4u, bottom - 4u, right, bottom + 4u, 256);
    LOAD_TILE(image + 0x80, 0xC040);
    DRAW_RECT(right - 4u, bottom - 4u, right + 4u, bottom + 4u, 256);
    SYNC();
}
