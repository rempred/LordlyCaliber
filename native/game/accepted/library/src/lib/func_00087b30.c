#include "game/army_org_draw_calls.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct { s32 cms, cmt, mask_s, mask_t; } TileMode;
extern TileMode D_801EECD8[];
#define FIELD COMBAT_DRAW_FIELD
#define FLAGS(tile, mode) (FIELD(tile, 24, 3) | FIELD((mode)->cmt, 18, 2) | \
                           FIELD((mode)->mask_t, 14, 4) | FIELD((mode)->cms, 8, 2) | \
                           FIELD((mode)->mask_s, 4, 4))
#define MAX_ONE(v) ((v) < 1 ? 1 : (v))
#define LOAD_COUNT(w, h) ((((w) * (h) + 3) >> 2) - 1)
#define DXT(w) ((2048 + MAX_ONE((w) / 16) - 1) / MAX_ONE((w) / 16))

void func_00087b30(void *palette, void *image, u16 width, u16 height, u16 index)
{
    TileMode *mode = &D_801EECD8[index];
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
    COMBAT_DRAW_PAIR(0xF5500000, FLAGS(7, mode));
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
        FIELD(LOAD_COUNT(width, height) < 2047 ? LOAD_COUNT(width, height) : 2047, 12, 12) |
        FIELD(DXT(width), 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400000 | FIELD(((width >> 1) + 7) >> 3, 9, 9), FLAGS(0, mode));
    COMBAT_DRAW_PAIR(0xF2000000, FIELD((width - 1) * 4, 12, 12) | FIELD((height - 1) * 4, 0, 12));
}
