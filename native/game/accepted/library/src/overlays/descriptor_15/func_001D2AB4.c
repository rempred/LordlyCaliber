#include "game/combat_draw_commands.h"
#include "game/descriptor_15_slot_state.h"
#include "game/descriptor_15_indexed_pixels.h"

extern s32 D_801B80E0[];

u8 func_00042c30(void);
u32 func_001CE0C4(s32 size, u32 width);
void func_001CE174(void *pixels, u32 texture_memory, u32 tile, int type, int format,
                   int width, int height, int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt, u32 shifts, u32 shiftt);
void func_001D2668(SizeCE *image, s32 left, s32 top, s32 width, s32 height, s32 x, s32 y);

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)
#define ADJUST(pixel, delta) (((s16)(pixel) * (s16)(delta)) >> 7)
#define CORRECTION(pixel, delta) ((s16)(delta) < 0 ? NONNEGATIVE(ADJUST(pixel, delta)) : NONPOSITIVE(ADJUST(pixel, delta)))

/* Clipping tests S as a halfword and T as a full shifted coordinate. */
#define DRAW_RECT(left, top, right, bottom, texture_s, texture_t) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)(((s16)(left) < 0) ? (u16)((texture_s) - CORRECTION(left, DELTA)) : (u16)(texture_s)) << 16) | \
         (u16)((texture_t) - ((s32)(top) < 0 ? CORRECTION(top, DELTA) : 0))); \
    EMIT(0xF1000000, (((u32)DELTA & 0xFFFF) << 16) | ((u32)DELTA & 0xFFFF)); \
    SYNC(); \
}

static inline void draw_scan_line(s32 screen_x, s32 scan, s32 coord_shift, s32 width,
                                  SizeCE *image, s32 step_shift, s32 y)
{
    s32 source_row, size, rows, row, stride;

    stride = func_001CE070(image->unk0[3], width);
    rows = 4096 / stride;
    if (image->unk0[2] == 2) {
        rows = 2048 / stride;
    }
    for (row = 0; row < 1; row += rows) {
        size = rows;
        if (1 - row < size) {
            size = 1 - row;
        }
        source_row = scan + row;
        func_001CE174(image + 1, 0, 0, image->unk0[2], image->unk0[3],
                      func_001CE0C4(image->unk0[3], image->w), image->h, 0, source_row,
                      func_001CE0C4(image->unk0[3], width) - 1, source_row + size - 1,
                      0, 0, 0, 0, 0, 0, 0);
        DRAW_RECT(screen_x, SCALED(y + row), SCALED(width) + screen_x, SCALED(y + row + size),
                  0, (u32)source_row << 5);
    }
}

void func_001D2AB4(s32 index)
{
    Descriptor15SceneSlot *slot;
    Descriptor15SlotState *state;
    s32 step_shift, column, x;
    SizeCE *image;
    s32 coord_shift;

    slot = D_801B80C0 + (index + 7);
    image = slot->data;
    state = &slot->state;
    coord_shift = (func_00042c30() ? 3 : 0) | 2;
    step_shift = func_00042c30() ? 9 : 10;
    x = (s32)slot->state.motion.x;
    if (index == 1) {
        s32 limit = D_801B80E0[state->motion.field0C];

        if (state->motion.field10 < limit) {
            state->motion.field10 += 2;
        } else if (state->motion.field10 > limit) {
            state->motion.field10 -= 2;
        } else if ((u32)++state->motion.field0C >= 12) {
            state->motion.field0C = 0;
        }

        column = 0;
        do {
            s32 scan;
            for (scan = 0; scan < image->h; ++scan) {
                s32 source_line, y;
                u32 width;
                s32 height, screen_x, offset, half_height;

                height = image->h;
                source_line = scan;
                half_height = height / 2;
                offset = state->motion.field10 * (source_line - half_height) / half_height * 2;
                width = image->w;
                screen_x = SCALED(x + column * width) + offset;
                y = (s32)(state->motion.y + (float)scan);
                draw_scan_line(screen_x, source_line, coord_shift, width, image, step_shift, y);
            }
            EMIT(0xE0000000, 0);
        } while (++column < 7);
    } else {
        for (column = 0; column < 6; column++) {
            if (index == 2) {
                s32 width = image->w;
                s32 screen_x = x + column * width;
                s32 y = (s32)state->motion.y;
                func_001D2668(image, 0, 0, width, image->h, screen_x, y);
            } else {
                s32 width = image->w;
                func_001CF3AC(image, x + column * width, (s32)state->motion.y);
            }
        }
    }
}

