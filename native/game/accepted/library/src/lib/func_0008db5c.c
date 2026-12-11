#include "game/army_org_draw_calls.h"
#include "game/army_org_panel_draw.h"
#include "game/scenario_panel_rect.h"

void func_0008db5c(s32 left, s32 top, s32 right, s32 bottom)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette, ARMY_ORG_PANEL_ASSETS->image, 16, 8, 7);
    PANEL_RECT(left, top, right - 8, top + 8, 8, 0);
    PANEL_RECT(left, top, left + 8, bottom, 8, 0);
    PANEL_RECT(right - 8, top, right, bottom, 0, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 64));
    COMBAT_DRAW_PAIR(0xF5500000, 0x0708C240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0701F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x8C240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C01C);
    PANEL_RECT(left, bottom - 8, right, bottom, 8, 0);
    PANEL_RECT(right - 8, bottom - 8, right, bottom, 0, 0);
}
