#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 *image;
    u8 *palette;
} PanelTextures;

extern u8 g_high_res_mode;
void func_00051a50(void *image, u16 width, u16 height, s32 cms, s32 cmt,
                   s32 mask_s, s32 mask_t);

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

void func_00058478(u16 selector, s32 left, s32 top, s32 right, s32 bottom)
{
    u8 *image;
    u8 *palette;
    s32 style;
    s32 step_shift = 10;
    s32 coord_shift = (g_high_res_mode ? 3 : 0) | 2;

    if (g_high_res_mode) {
        step_shift = 9;
    }
    if (selector & 0xFF00) {
        selector &= 0xFF00;
    }
    switch (selector) {
    case 4:
    case 0x100:
    case 0x200:
    case 0x1000:
        image = TEXTURES->image + 0x900;
        palette = TEXTURES->palette + 0x40;
        style = 1;
        break;
    case 0x400:
    case 0x800:
        image = TEXTURES->image + 0xA00;
        palette = TEXTURES->palette + 0x60;
        style = 2;
        break;
    case 0x2000:
        image = TEXTURES->image + 0x1360;
        palette = TEXTURES->palette + 0x160;
        style = 1;
        break;
    case 0x3000:
        image = TEXTURES->image + 0x1500;
        palette = TEXTURES->palette + 0x200;
        style = 1;
        break;
    default:
        image = TEXTURES->image + 0x800;
        palette = TEXTURES->palette + 0x20;
        style = 1;
        break;
    }

    SYNC();
    EMIT(0xE200001C, 0x0F0A7008);
    EMIT(0xFCFFFFFF, 0xFFFCF279);
    EMIT(0xE3000C00, 0);
    EMIT(0xFD100000, (u32)palette);
    EMIT(0xE8000000, 0);
    EMIT(0xF5000100, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF0000000, 0x0703C000);
    SYNC();

    switch (style) {
    case 1:
        func_00051a50(image, 16, 8, 2, 2, 4, 3);
        DRAW_RECT(left - 4u, top - 4u, right, top + 4u, 256);
        DRAW_RECT(left - 4u, top - 4u, left + 4u, bottom, 256);
        func_00051a50(image + 0x40, 16, 8, 2, 2, 4, 3);
        DRAW_RECT(right - 4u, top - 4u, right + 4u, bottom, 256);
        LOAD_TILE(image + 0xC0, 0x8C240);
        DRAW_RECT(left - 4u, bottom - 4u, right, bottom + 4u, 256);
        LOAD_TILE(image + 0x80, 0x8C240);
        DRAW_RECT(right - 4u, bottom - 4u, right + 4u, bottom + 4u, 256);
        break;
    case 2:
        LOAD_TILE(image, 0xC000);
        DRAW_RECT(left - 4u, top, left + 4u, bottom, 0);
        DRAW_RECT(right - 4u, top, right + 4u, bottom, 256);
        LOAD_TILE(image + 0x40, 0x240);
        DRAW_RECT(left - 4u, bottom - 4u, right, bottom + 4u, 256);
        DRAW_RECT(right - 4u, bottom - 4u, right + 4u, bottom + 4u, 0);
        LOAD_TILE(image + 0x80, 0x240);
        DRAW_RECT(left - 4u, top - 4u, right, top + 4u, 256);
        DRAW_RECT(right - 4u, top - 4u, right + 4u, top + 4u, 0);
        break;
    }
    SYNC();
}
