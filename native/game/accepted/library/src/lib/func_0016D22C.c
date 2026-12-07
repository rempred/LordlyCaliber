#include "game/scenario_loader_165fc0.h"
#include "game/cutscene_panels.h"
#include "game/texture_load_calls.h"
#include "game/combat_draw_commands.h"

extern u8 D_80213648[];
void func_0004cb6c(s32, s32, s32, s32, s32, s32, s32);
void func_001524F4(s32, s32, s32, s32);
void func_00151F40(s32, s32, s32);

void func_0016D22C(Panel *panel, u8 mode)
{
    s32 x = panel->field2C;
    s32 y = panel->field30;
    s32 label_x;
    s32 left, top;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    func_001524F4(panel->field2C - 3, 0, panel->field34 + 3, 240);
    label_x = x + 6;
    switch (mode) {
    case 1:
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_00151F40(label_x + 6, y - 5, 0x53);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    case 2:
        y -= 5;
        func_000E4C54(0x02093576, 3, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400200, 0x01014200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x0101C01C);
        left = panel->field2C;
        top = panel->field30;
        func_0004cb6c(left - 4, top + 25, left + 103, top + 30, 0, 0, 1);
        func_0004cb6c(left + 104, top + 25, left + 111, top + 30, 8, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xF2000060, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_00151F40(label_x, y + 1, 0x54);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xF2000040, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_00151F40(label_x, y + 30, 0x55);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    case 3:
        func_000E4C54(0x02093576, 3, 1);
        COMBAT_DRAW_PAIR(0xF2000040, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_00151F40(label_x, y - 5, 0x55);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    }
}
