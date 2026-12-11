#include "game/descriptor_15_image_slots.h"
#include "game/combat_draw_commands.h"

u8 func_00042c30(void);
void func_001CE174(void *image, u32 textureMemory, u32 tile,
                   int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt);

static inline u32 row_bytes(s32 size, u32 width)
{
    if (size == 3) {
        return ((width + 3) >> 2) << 4;
    }
    if (size == 2) {
        return ((width + 3) >> 2) << 3;
    }
    if (size == 1) {
        return ((width + 7) >> 3) << 3;
    }
    return ((width + 15) >> 4) << 3;
}

static inline u32 tile_width(s32 size, u32 width)
{
    if (size == 3) {
        return ((width + 3) >> 2) << 2;
    }
    if (size == 2) {
        return ((width + 3) >> 2) << 2;
    }
    if (size == 1) {
        return ((width + 7) >> 3) << 3;
    }
    return ((width + 15) >> 4) << 4;
}

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)
/* Clipping advances the texture origin in units of 1/32 texel. */
#define ADJUST(pixel, delta) (((s16)SCALED(pixel) * (s16)(delta)) >> 7)
#define CORRECTION(pixel, delta) \
    ((s16)(delta) < 0 ? NONNEGATIVE(ADJUST(pixel, delta)) : NONPOSITIVE(ADJUST(pixel, delta)))

/* The texture S test uses a signed halfword. The T test uses the full shifted coordinate. */
#define START_S(pixel, texel) \
    ((s16)SCALED(pixel) < 0 ? (u16)((texel) - CORRECTION(pixel, DELTA)) : (u16)(texel))
#define START_T(pixel, texel) \
    ((u16)((texel) - (SCALED(pixel) < 0 ? CORRECTION(pixel, DELTA) : 0)))

#define DRAW_RECT(left, top, right, bottom, texture_s, texture_t) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, ((u32)START_S(left, texture_s) << 16) | START_T(top, texture_t)); \
    EMIT(0xF1000000, ((u32)(u16)DELTA << 16) | (u16)DELTA); \
    SYNC(); \
}

void func_001CEE8C(SizeCE *image, s32 left, s32 top, s32 width, s32 height, s32 x, s32 y)
{
    s32 coord_shift = (func_00042c30() ? 3 : 0) | 2;
    s32 step_shift = func_00042c30() ? 9 : 10;
    s32 stride = row_bytes(image->unk0[3], width);
    s32 row;
    s32 rows = 0x1000 / stride;
    if (image->unk0[2] == 2) rows = 0x800 / stride;
    for (row = 0; row < height; row += rows) {
        s32 size = rows;
        if (height - row < size) size = height - row;
        func_001CE174(image + 1, 0, 0, image->unk0[2], image->unk0[3],
                      tile_width(image->unk0[3], image->w), image->h, left, top + row,
                      left + tile_width(image->unk0[3], width) - 1, top + row + size - 1,
                      0, 0, 0, 0, 0, 0, 0);
        DRAW_RECT(x, y + row, x + width, y + row + size, (u32)left << 5, (u32)(top + row) << 5);
    }
    EMIT(0xE0000000, 0);
    SYNC();
}
