#include "game/army_org_window.h"

void func_000b91e4(u8 *slot, s32 left, s32 top, s32 right, volatile s32 bottom)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)slot;
    s32 bottom_word;

    bottom_word = bottom;
    window->pending = window->callback;
    window->target[0] = (s16)left;
    window->target[1] = (s16)top;
    window->target[2] = (s16)right;
    window->target[3] = (s16)bottom_word;
    window->type = 6;
    window->mode = 0x8002;
}
