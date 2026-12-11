#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"
#include "game/cold_boot_loader_panels.h"

void func_000523b4(s32 alpha);

extern u32 g_player_goth;

void func_0007f8bc(Panel *panel, s32 index)
{
    s32 x = panel->field2C;
    s32 y = panel->field30;
    s16 alpha = *(s16 *)((u8 *)panel + index * 2 + 0x18);
    if (alpha) {
        func_000523b4(alpha);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        func_0007e4f0((u8 *)D_80197AF8->buffer10 + 0x2A0, (u8 *)D_80197AF8->buffer0C + 0x948, 64, 64, 0);
        func_0008265c(x + 8, y + 8, g_player_goth, 7);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)D_80197AF8->buffer10 + 0x320));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)((u8 *)D_80197AF8->buffer0C + 0x2828));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x0717F2AB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400600, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC07C);
        func_0007e7ac(x + 60, y + 10, 17);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_0007e7ac(x + 8, y - 6, 18);
        func_0007e7ac(x + 32, y - 6, 19);
    }
}
