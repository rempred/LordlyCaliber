#include "game/chapter_card.h"
#include "game/boot_command_stream.h"

extern u8 func_00042c30(void);
extern void func_0028BFE8(void);

#define LOAD_BLOCK(count, width) { \
    CombatDrawCommand *packet = g_display_list_cursor++; \
    s32 last_texel, numerator; \
    u32 fields; \
    packet->first = 0xF3000000; \
    numerator = (width) / 16 > 0 ? (width) / 16 + 2047 : 2048; \
    last_texel = (count); \
    fields = 0x07000000 | COMBAT_DRAW_FIELD(last_texel < 2047 ? last_texel : 2047, 12, 12); \
    if ((width) / 16 > 0) { \
        packet->second = fields | COMBAT_DRAW_FIELD(numerator / ((width) / 16), 0, 12); \
    } else { \
        packet->second = fields | COMBAT_DRAW_FIELD(numerator, 0, 12); \
    } \
}

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)

#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)
/* Clipping advances the texture origin in units of 1/32 texel. */
#define ADJUST(pixel) (((s16)SCALED(pixel) * (s16)DELTA) >> 7)
#define CORRECTION(pixel) ((s16)DELTA < 0 ? NONNEGATIVE(ADJUST(pixel)) : NONPOSITIVE(ADJUST(pixel)))

#define LOAD_STRIP(pixels, width, height, flags, count) { \
    EMIT(0xFD500000, (u32)(pixels)); \
    EMIT(0xF5500000, 0x07000000 | (flags)); \
    EMIT(0xE6000000, 0); \
    LOAD_BLOCK(count, (width)); \
    SYNC(); \
    EMIT(0xF5400000 | COMBAT_DRAW_FIELD((((width) >> 1) + 7) >> 3, 9, 9), (flags)); \
    EMIT(0xF2000000, COMBAT_DRAW_FIELD(((width) - 1) * 4, 12, 12) | COMBAT_DRAW_FIELD(((height) - 1) * 4, 0, 12)); \
}

/* The texture S test uses a signed halfword. The T test uses the full shifted coordinate. */
#define DRAW_RECT(left, top, right, bottom, texture_s) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)((texture_s) - ((s16)SCALED(left) < 0 ? CORRECTION(left) : 0)) << 16) | \
         (u16)(-(SCALED(top) < 0 ? CORRECTION(top) : 0))); \
    EMIT(0xF1000000, ((u32)(u16)DELTA << 16) | (u16)DELTA); \
    SYNC(); \
}

/* Each image has a body followed by an eight-row strip. */
#define BODY_HEIGHT(image) ((s32)(image)->height - 8)
#define BLOCK_COUNT(width, height) ((((s32)(width) * (height) + 3) >> 2) - 1)

#define DRAW_IMAGE(entry, x0, x1, flags) { \
    u8 *palette; \
    image = boot_command_stream_dispatch(0x02093576, 0, -3, entry); \
    width = func_0028acdc(image->field03, image->width); \
    row_bytes = func_0028ac88(image->field03, image->width); \
    pixels = image->pixels; \
    height = image->height; \
    palette = (u8 *)image + (row_bytes * (s32)(u16)height + 8); \
    EMIT(0xFD100000, (u32)palette); \
    EMIT(0xE8000000, 0); \
    EMIT(0xF5000100, 0x07000000); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF0000000, 0x0703C000); \
    SYNC(); \
    LOAD_STRIP(pixels, width, BODY_HEIGHT(image), flags, BLOCK_COUNT(width, BODY_HEIGHT(image))); \
    DRAW_RECT(x0, top, x1, bottom - 8u, 0); \
    LOAD_STRIP(pixels + row_bytes * BODY_HEIGHT(image), width, 8, flags, width * 2 - 1); \
    DRAW_RECT(x0, bottom - 8u, x1, bottom, 0); \
}

void func_002918F4(u8 unused, s32 left, s32 top, s32 right, s32 bottom) {
    u8 *pixels;
    TitleImageHeader *image;
    u8 mode = func_00042c30();
    s16 coord_shift;
    s16 step_shift;
    s16 width, row_bytes;
    u16 height;

    func_0028BFE8();
    coord_shift = 2;
    if (mode == 1) {
        coord_shift = 3;
        step_shift = 9;
    } else {
        step_shift = 10;
    }
    EMIT(0xFA000000, 0xFFFFFFFF);
    SYNC();

    DRAW_IMAGE(1, left + 8u, right - 8u, 0x40);
    DRAW_IMAGE(0, left, left + 8u, 0);
    DRAW_IMAGE(2, right - 8u, right, 0);
    SYNC();
}
