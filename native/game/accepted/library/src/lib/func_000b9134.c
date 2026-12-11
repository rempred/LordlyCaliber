#include "game/army_org_window.h"

void func_000b9134(u8 *slot, ArmyOrgWindowCallback alternate, ArmyOrgWindowCallback pending, s32 left, volatile s32 top, volatile s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    window->alternate = alternate;
    window->pending = pending;
    window->target[0] = (s16)left;
    window->target[1] = (s16)top;
    window->target[2] = (s16)right;
    window->target[3] = (s16)bottom;
    window->type = 4;
    window->mode = 0x8000;
}

