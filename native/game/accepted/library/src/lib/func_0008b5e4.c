#include "game/scenario_panel_rect.h"

void func_0008b5e4(s32 x, s32 y, u8 index)
{
    PANEL_RECT(x, y, x + 4, y + 4, (index & 1) * 4, (index / 2) * 4);
}
