#include "game/army_org_window.h"

u8 *func_000b8e70(s32 id)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if ((window->flags & 1) && window->id == (u16)id) {
            return (u8 *)window;
        }
    }
    return 0;
}

