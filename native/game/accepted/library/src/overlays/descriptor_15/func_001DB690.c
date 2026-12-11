#include "game/scenario_loader_draw.h"

extern u8 *D_801B8730;
extern u8 D_801B8740[];
u16 func_0004f3c8(s8 *text);
void func_0004f2ac(u8 *text, s32 x, s32 y);
void func_00050604(void);
void func_00050614(void);

void func_001DB690(Panel *panel, s32 index)
{
    s32 width;

    func_000523b4(PANEL_ALPHA(panel, index));
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801B8740);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00050604();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    width = func_0004f3c8((s8 *)D_801B8730);
    func_0004f2ac(D_801B8730, panel->field2C + (256 - width) / 2, panel->field30 + 6);
    func_00050614();
}
