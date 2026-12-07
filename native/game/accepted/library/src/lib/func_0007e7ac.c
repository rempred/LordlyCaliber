#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

#define QUARTER(p) ((s32)((u32)(p) << 2))
#define CLIP(p) ((u32)((s16)QUARTER(p) > 0 ? (s16)QUARTER(p) : 0) & 0xFFF)
#define ADJUST(p) (((s16)QUARTER(p) * 1024) >> 7)
#define NEG(p) (ADJUST(p) < 0 ? ADJUST(p) : 0)

void func_0007e7ac(s32 x, s32 y, u16 index)
{
    Loader79730Tile *tile = &D_801A6FB8[index];
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (CLIP(x + tile->width) << 12) | CLIP(y + tile->height),
                     (CLIP(x) << 12) | CLIP(y));
    COMBAT_DRAW_PAIR(0xE1000000,
        COMBAT_DRAW_FIELD((tile->s << 5) - ((s16)QUARTER(x) < 0 ? NEG(x) : 0), 16, 16) |
        COMBAT_DRAW_FIELD((tile->t << 5) - (QUARTER(y) < 0 ? NEG(y) : 0), 0, 16));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
