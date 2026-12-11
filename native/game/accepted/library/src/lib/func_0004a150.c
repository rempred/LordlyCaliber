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

/* Screen coordinates use quarter pixels. The texture origin uses five fractional bits. */
#define QUARTER(pixel) ((s32)((u32)(pixel) * 4u))
/* Form the hardware field with the sign mask of the narrowed coordinate. */
#define CLIPPED(pixel) (((u32)QUARTER(pixel) & (u32)(~(s32)(s16)QUARTER(pixel) >> 31)) & 0xFFC)
#define NEGATIVE_TEX_OFFSET(pixel) ((s16)QUARTER(pixel) * 8 < 0 ? (s16)QUARTER(pixel) * 8 : 0)

/* Keep the opcode with the bottom edge when packing the lower-right corner. */
#define DRAW_RECT(left, top, right, bottom, start_s) { \
    SYNC(); \
    EMIT((CLIPPED(right) << 12) | ((0xE4000000 | CLIPPED(bottom)) & 0xFF000FFFu), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)((start_s) - ((s16)QUARTER(left) < 0 ? NEGATIVE_TEX_OFFSET(left) : 0)) << 16) | \
         (u16)(QUARTER(top) < 0 ? -NEGATIVE_TEX_OFFSET(top) : 0)); \
    EMIT(0xF1000000, 0x04000400); \
    SYNC(); \
}

void func_0004a150(u16 id, s32 x0, s32 y0, s32 x1, s32 y1)
{
    u8 *image;
    u8 *palette;
    s32 style;

    switch (id) {
    case 1:
        image = TEXTURES->image + 0x900;
        palette = TEXTURES->palette + 0x40;
        style = 1;
        break;
    case 2:
        image = TEXTURES->image + 0xA00;
        palette = TEXTURES->palette + 0x60;
        style = 2;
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
        LOAD_TILE(image, 0x8C240);
        DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256);
        DRAW_RECT(x0 - 4u, y0 - 4u, x0 + 4u, y1, 256);
        LOAD_TILE(image + 0x40, 0x8C240);
        DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y1, 256);
        LOAD_TILE(image + 0xC0, 0x8C240);
        DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256);
        LOAD_TILE(image + 0x80, 0x8C240);
        DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 256);
        break;
    case 2:
        LOAD_TILE(image, 0xC000);
        DRAW_RECT(x0 - 4u, y0, x0 + 4u, y1, 0);
        DRAW_RECT(x1 - 4u, y0, x1 + 4u, y1, 256);
        LOAD_TILE(image + 0x40, 0x240);
        DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256);
        DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 0);
        LOAD_TILE(image + 0x80, 0x240);
        DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256);
        DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y0 + 4u, 0);
        break;
    }
}
