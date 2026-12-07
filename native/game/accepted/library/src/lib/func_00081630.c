#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

s32 func_0005148c(void *text);
void func_0004ef34(void *text, s32 x, s32 y);

#define QUARTER(v) ((s16)((v) * 4))
#define EDGE(v) ((u32)(QUARTER(v) > 0 ? QUARTER(v) : 0) & 0xFFF)
#define STEP(v) (((s32)QUARTER(v) * 1024) >> 7)
#define NEGATIVE(v) ((v) < 0 ? (v) : 0)
#define LABEL (D_801A7510[D_80197AF8->nodes[1 + D_80197AF8->pathIndex] - 1].text)

void func_00081630(s32 x, s32 y)
{
    s32 right;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80197AF8->buffer04);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_80197AF8->buffer04 + 0x6F0));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x072DF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5481000, 0x260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC058);
    right = x + func_0005148c(LABEL);
    func_0007e7ac(x, y, 7);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (EDGE(right) << 12) | EDGE(y + 23), (EDGE(x + 24) << 12) | EDGE(y));
    COMBAT_DRAW_PAIR(0xE1000000,
        ((u32)(0x7E0 - (QUARTER(x + 24) < 0 ? NEGATIVE(STEP(x + 24)) : 0)) << 16) |
        ((0 - (y * 4 < 0 ? NEGATIVE(STEP(y)) : 0)) & 0xFFFF));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0007e7ac(right, y, 8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0004ef34(LABEL, x + 12, y + 4);
}
