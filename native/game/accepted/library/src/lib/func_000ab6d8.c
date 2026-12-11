#include "common/types.h"
#include "game/combat_draw_commands.h"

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
#define DRAW_RECT(left, top, right, bottom, start_s, start_t) { \
    SYNC(); \
    EMIT((CLIPPED(right) << 12) | ((0xE4000000 | CLIPPED(bottom)) & 0xFF000FFFu), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)((start_s) - ((s16)QUARTER(left) < 0 ? NEGATIVE_TEX_OFFSET(left) : 0)) << 16) | \
         (u16)((start_t) - (QUARTER(top) < 0 ? NEGATIVE_TEX_OFFSET(top) : 0))); \
    EMIT(0xF1000000, 0x04000400); \
    SYNC(); \
}

extern CombatDrawCommand D_06003818[];
extern u8 D_060036F0[];
extern CombatDrawCommand D_06003960[];
extern u8 D_06003878[];
extern CombatDrawCommand D_06003690[];
extern u8 D_060034C0[];

void func_000ab6d8(u16 id, u8 edges, s32 x0, s32 y0, s32 x1, s32 y1)
{
    u8 *texture;
    s32 style;
    if (id & 0xFF00) {
        id &= 0xFF00;
    }
    switch (id) {
    case 4:
    case 5:
    case 0x100:
    case 0x200:
        EMIT(0xDE000000, (u32)D_06003818);
        texture = D_060036F0;
        style = 1;
        break;
    case 0x400:
    case 0x800:
        EMIT(0xDE000000, (u32)D_06003960);
        texture = D_06003878;
        style = 2;
        break;
    default:
        EMIT(0xDE000000, (u32)D_06003690);
        texture = D_060034C0;
        style = 1;
        break;
    }

    switch (style) {
    case 1:
        LOAD_TILE(texture, 0x8C240);
        if (edges & 1) {
            DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256, 0);
            DRAW_RECT(x0 - 4u, y0 - 4u, x0 + 4u, y1, 256, 0);
        } else {
            DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 480, 0);
            DRAW_RECT(x0 - 4u, y0, x0 + 4u, y1, 256, 224);
        }
        LOAD_TILE(texture + 0x40, 0x8C240);
        if (edges & 2) {
            DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y1 + 1u, 256, 0);
        } else {
            DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y1 + 1u, 256, 224);
        }
        LOAD_TILE(texture + 0xC0, 0x8C240);
        if (edges & 4) {
            DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256, 0);
        } else {
            DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 480, 0);
        }
        LOAD_TILE(texture + 0x80, 0x8C240);
        if (edges & 8) {
            DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 256, 0);
        }
        break;
    case 2:
        LOAD_TILE(texture, 0xC000);
        DRAW_RECT(x0 - 4u, y0, x0 + 4u, y1, 0, 0);
        DRAW_RECT(x1 - 4u, y0, x1 + 4u, y1, 256, 0);
        LOAD_TILE(texture + 0x40, 0x240);
        DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256, 0);
        DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 0, 0);
        LOAD_TILE(texture + 0x80, 0x240);
        DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256, 0);
        DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y0 + 4u, 0, 0);
        break;
    }
}
