#include "game/army_org_window.h"

s32 func_000b8e18(s32 id)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if ((window->flags & 1) && window->id == (u16)id) {
            return (s16)index;
        }
    }
    return -1;
}

