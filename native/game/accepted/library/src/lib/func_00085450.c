#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

#define PAIR COMBAT_DRAW_PAIR
#define TILE(op, x, y) ((u32)(op) | COMBAT_DRAW_FIELD(x, 12, 12) | COMBAT_DRAW_FIELD(y, 0, 12))
#define XY(x, y) (COMBAT_DRAW_FIELD(x, 12, 12) | COMBAT_DRAW_FIELD(y, 0, 12))

void func_00085450(s32 x, s32 y, s32 c)
{
    s32 column = (c - 'A') % 16;
    s32 s = column * 16;
    s32 row = (c - 'A') / 16;
    s32 t = row * 16;
    PAIR(0xFD08007F, (u32)((u8 *)D_80197AF8->palette + 0x20));
    PAIR(0xF5080200, 0x07080200);
    PAIR(0xE6000000, 0);
    PAIR(TILE(0xF4000000, s * 2, t * 4), TILE(0x07000000, (s + 16) * 2, (t + 16) * 4));
    PAIR(0xE7000000, 0);
    PAIR(0xF5000200, 0x00080200);
    PAIR(TILE(0xF2000000, s * 4, t * 4), XY((s + 16) * 4, (t + 16) * 4));
    PAIR(0xE7000000, 0);
    PAIR(TILE(0xE4000000, (x + 16) * 4, (y + 16) * 4), XY(x * 4, y * 4));
    PAIR(0xE1000000, COMBAT_DRAW_FIELD(column * 512, 16, 16) | COMBAT_DRAW_FIELD(t * 32, 0, 16));
    PAIR(0xF1000000, 0x04000400);
    PAIR(0xE7000000, 0);
}
