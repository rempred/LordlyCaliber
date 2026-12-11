#include "game/army_org_window.h"

void func_000b9014(u8 *slot, s32 left, s32 top, s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->start[0] = (s16)left;
    window->start[1] = (s16)top;
    window->start[2] = (s16)right;
    window->start[3] = (s16)bottom;
}

