#include "game/scenario_1b_scene.h"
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
#define POSITIVE(x) ((x) > 0 ? (x) : 0)
#define ADJUST(x) ((s16)QUARTER(x) * 8)
#define NEGATIVE(x) ((x) < 0 ? (x) : 0)
#define LEFT (x + frame->part[part].x)
#define TOP (y + row + frame->part[part].y)
#define RIGHT (LEFT + frame->part[part].w)
#define BOTTOM (TOP + rows)
#define MIRROR_RIGHT (x - frame->part[part].x)
#define MIRROR_LEFT (x - (width + frame->part[part].x))
#define LINE (((((s32)image->width * 2 + 7) >> 3) & 0x1FF) << 9)
#define END_X (((((u32)image->width - 1) * 4) & 0xFFF) << 12)

static inline s32 image_pitch(SpriteImage *image)
{
    u32 format = image->format;
    u32 width = image->width;
    if (format == 3)
        return ((width + 3) >> 2) << 4;
    if (format == 2)
        return ((width + 3) >> 2) << 3;
    if (format == 1)
        return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 3;
}

static inline s32 tile_width(SpriteImage *image)
{
    u32 format = image->format;
    u32 width = image->width;
    if (format == 3)
        return ((width + 3) >> 2) << 2;
    if (format == 2)
        return ((width + 3) >> 2) << 2;
    if (format == 1)
        return ((width + 7) >> 3) << 3;
    return ((width + 15) >> 4) << 4;
}

void func_001B924C(SprSet **sets, s32 list, s32 slot, s32 primary, s32 mirrored, s32 origin_x,
                   s32 origin_y)
{
    SprSet *set;
    SprFrame *frame;
    u32 part, row;
    if (primary)
        set = sets[0];
    else
        set = sets[1];
    if (list == 0) {
        for (part = 0; part < set->nFrames; part++) {
            if (set->frames[part].idx == set->l[0].id[slot])
                break;
        }
    } else {
        for (part = 0; part < set->nFrames; part++) {
            if (set->frames[part].idx == set->l[1].id[slot])
                break;
        }
    }
    frame = &set->frames[part];
    {
        s32 x = origin_x, y = origin_y;
        for (part = 0; part < frame->n; part++) {
            SpriteImage *image = frame->img[part];
            s32 pitch = image_pitch(image);
            s32 width = tile_width(image);
            s32 limit = 4096 / pitch;
            for (row = 0; row < frame->part[part].h; row += limit) {
                u32 rows, first_y;
                rows = MINIMUM(frame->part[part].h - row, (u32)limit);
                first_y = (row * 4) & 0xFFF;

                PAIR(0xFD180000 | ((width - 1) & 0xFFF), (u32)(image + 1));
                PAIR(0xF5180000 | LINE, 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF4000000 | first_y, 0x07000000 | END_X | (((row + rows - 1) * 4) & 0xFFF));
                SYNC();
                PAIR(0xF5180000 | LINE, 0);
                PAIR(0xF2000000 | first_y, END_X | (((row + rows - 1) * 4) & 0xFFF));
                if (mirrored) {
                    SYNC();
                    PAIR(0xE4000000 | (CLIPPED(MIRROR_RIGHT) << 12) | CLIPPED(BOTTOM),
                         (CLIPPED(MIRROR_LEFT) << 12) | CLIPPED(TOP));
                    PAIR(0xE1000000,
                         ((u32)(((s16)QUARTER(MIRROR_LEFT) < 0)
                                    ? ((width - 1) * 32) -
                                          POSITIVE(((s16)QUARTER(MIRROR_LEFT) * -1024) >> 7)
                                    : (u16)((width - 1) * 32))
                          << 16) |
                             (u16)((row << 5) - (QUARTER(TOP) < 0 ? NEGATIVE(ADJUST(TOP)) : 0)));
                    PAIR(0xF1000000, 0xFC000400);
                    SYNC();
                } else {
                    SYNC();
                    PAIR(0xE4000000 | (CLIPPED(RIGHT) << 12) | CLIPPED(BOTTOM),
                         (CLIPPED(LEFT) << 12) | CLIPPED(TOP));
                    PAIR(0xE1000000,
                         ((u32)(0 - ((s16)QUARTER(LEFT) < 0 ? NEGATIVE(ADJUST(LEFT)) : 0)) << 16) |
                             (u16)((row << 5) - (QUARTER(TOP) < 0 ? NEGATIVE(ADJUST(TOP)) : 0)));
                    PAIR(0xF1000000, 0x04000400);
                    SYNC();
                }
            }
        }
    }
}
