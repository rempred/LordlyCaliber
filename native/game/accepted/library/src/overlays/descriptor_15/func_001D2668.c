#include "game/descriptor_15_image_slots.h"
#include "game/combat_draw_commands.h"

u8 func_00042c30(void);
void func_001CE174(void *image, u32 textureMemory, u32 tile,
                   int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt);

u32 func_001CE070(s32 size, u32 width);
u32 func_001CE0C4(s32 size, u32 width);

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)
/* Clipping advances the texture origin in units of 1/32 texel. */
#define ADJUST(pixel, delta) (((s16)SCALED(pixel) * (s16)(delta)) >> 7)
#define MIRRORED_DELTA ((s32)(~0u << step_shift))
#define CLIPPED_TEXEL(origin, pixel, step) \
    ((s16)(step) < 0 ? (origin) - NONNEGATIVE(ADJUST(pixel, step)) \
                     : (origin) - NONPOSITIVE(ADJUST(pixel, step)))

void func_001D2668(SizeCE *image, s32 left, s32 top, s32 width, s32 height, s32 x, s32 y)
{
    if (!image) return;
    {
        s32 coord_shift = (func_00042c30() ? 3 : 0) | 2;
        s32 step_shift = func_00042c30() ? 9 : 10;
        s32 stride = func_001CE070(image->unk0[3], width);
        s32 rows = 0x1000 / stride;
        s32 row;
        if (image->unk0[2] == 2) rows = 0x800 / stride;
        for (row = 0; row < height; row += rows) {
            s32 size = rows;
            s32 source_row;
            if (height - row < size) size = height - row;
            source_row = top + row;
            func_001CE174(image + 1, 0, 0, image->unk0[2], image->unk0[3],
                          func_001CE0C4(image->unk0[3], image->w), image->h, left, source_row,
                          left + func_001CE0C4(image->unk0[3], width) - 1, source_row + size - 1,
                          0, 0, 0, 0, 0, 0, 0);
            SYNC();
            EMIT(0xE4000000 | (CLIPPED(x + width) << 12) | CLIPPED(y + row + size),
                 (CLIPPED(x) << 12) | CLIPPED(y + row));
            {
                u32 preceding, end_texel;
                s32 tile_width, s_start;
                CombatDrawCommand *command;
                u32 t_start;

                command = g_display_list_cursor++;
                command->first = 0xE1000000;
                tile_width = func_001CE0C4(image->unk0[3], image->w);
                preceding = (u32)left - 1;
                end_texel = preceding + tile_width;
                s_start = (u32)end_texel << 5;
                t_start = (u32)source_row << 5;
                command->second =
                    ((s16)SCALED(x) < 0 ? (u32)(u16)CLIPPED_TEXEL(s_start, x, MIRRORED_DELTA) << 16
                                        : (u32)(u16)s_start << 16) |
                    (SCALED(y + row) < 0 ? (u32)CLIPPED_TEXEL(t_start, y + row, DELTA) & 0xFFFF
                                         : t_start & 0xFFFF);
            }
            EMIT(0xF1000000, ((u32)(u16)MIRRORED_DELTA << 16) | (u16)DELTA);
            SYNC();
        }
        EMIT(0xE0000000, 0);
    }
}
