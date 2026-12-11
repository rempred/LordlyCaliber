#include "game/army_org_window.h"

void func_000b90e4(u8 *slot, ArmyOrgWindowCallback pending, s32 left, s32 top, volatile s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->pending = pending;
    window->target[0] = (s16)left;
    window->target[1] = (s16)top;
    window->target[2] = (s16)right;
    window->target[3] = (s16)bottom;
    window->type = 3;
    window->mode = 0x8000;
}

