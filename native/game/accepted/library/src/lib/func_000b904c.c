#include "game/army_org_window.h"

void func_000b904c(u8 *slot, s16 left, s16 top, s16 right, s16 bottom,
                   s16 end_left, s16 end_top, s16 end_right, s16 end_bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->current[0] = window->start[0] = left;
    window->current[1] = window->start[1] = top;
    window->current[2] = window->start[2] = right;
    window->current[3] = window->start[3] = bottom;
    window->target[0] = end_left;
    window->target[1] = end_top;
    window->target[2] = end_right;
    window->target[3] = end_bottom;
    window->type = 1;
    window->mode = 0x8000;
}

