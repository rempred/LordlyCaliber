#include "game/ovl01_sprite.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 magic[2], field02, format;
    u16 width, height;
} SpriteImage;

#define MINIMUM(a, b) ((a) < (b) ? (a) : (b))
#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(0xE7000000, 0)
#define QUARTER(x) ((s32)((u32)(x) << 2))
#define CLIPPED(x) ((u32)((s16)QUARTER(x) > 0 ? (s16)QUARTER(x) : 0) & 0xFFF)
#define ADJUST(x) ((s16)QUARTER(x) * 8)
#define NEGATIVE(x) ((x) < 0 ? (x) : 0)
#define LEFT (entry_x + entry->parts[frame_index].x)
#define TOP (entry_y + row + entry->parts[frame_index].y)
#define RIGHT (LEFT + entry->parts[frame_index].width)
#define BOTTOM (TOP + rows)
#define LINE (((((s32)image->width * 2 + 7) >> 3) & 0x1FF) << 9)
#define END_X (((((u32)image->width - 1) * 4) & 0xFFF) << 12)

static inline s32 image_pitch(SpriteImage *image)
{
    u32 format = image->format;
    u32 width = image->width;
    if (format == 3) return ((width + 3) >> 2) << 4;
    if (format == 2) return ((width + 3) >> 2) << 3;
    if (format == 1) return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 3;
}

static inline s32 tile_width(SpriteImage *image)
{
    u32 format = image->format;
    u32 width = image->width;
    if (format == 3) return ((width + 3) >> 2) << 2;
    if (format == 2) return ((width + 3) >> 2) << 2;
    if (format == 1) return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 4;
}

void func_00070988(SpriteTable *table, s32 x, s32 y)
{
    u32 entry_index;
    u32 frame_index, row;

    for (entry_index = 0; entry_index < table->count; entry_index++) {
        SpriteEntry *entry = &table->entries[entry_index];
        s32 entry_x = x + entry->x;
        s32 entry_y = y + entry->y;

        for (frame_index = 0; frame_index < entry->count; frame_index++) {
            SpriteImage *image = entry->frames[frame_index];
            s32 pitch = image_pitch(image);
            s32 width = tile_width(image);
            s32 limit = 4096 / pitch;

            for (row = 0; row < entry->parts[frame_index].height; row += limit) {
                u32 rows;
                u32 first_y;
                u32 last_y;

                rows = MINIMUM(entry->parts[frame_index].height - row, (u32)limit);
                first_y = (row * 4) & 0xFFF;
                last_y = ((row + rows - 1) * 4) & 0xFFF;
                PAIR(0xFD180000 | ((width - 1) & 0xFFF), (u32)(image + 1));
                PAIR(0xF5180000 | LINE, 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF4000000 | first_y, 0x07000000 | END_X | last_y);
                SYNC();
                PAIR(0xF5180000 | LINE, 0);
                PAIR(0xF2000000 | first_y, END_X | last_y);
                SYNC();
                PAIR(0xE4000000 | (CLIPPED(RIGHT) << 12) | CLIPPED(BOTTOM),
                     (CLIPPED(LEFT) << 12) | CLIPPED(TOP));
                PAIR(0xE1000000, ((u32)(0 - ((s16)QUARTER(LEFT) < 0 ? NEGATIVE(ADJUST(LEFT)) : 0)) << 16) |
                     (u16)((row << 5) - (QUARTER(TOP) < 0 ? NEGATIVE(ADJUST(TOP)) : 0)));
                PAIR(0xF1000000, 0x04000400);
                SYNC();
            }
        }
    }
}
