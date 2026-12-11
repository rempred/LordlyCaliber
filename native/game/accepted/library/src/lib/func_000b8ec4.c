#include "game/army_org_window.h"

u8 *func_000b8ec4(void)
{
    s32 index;
    ArmyOrgWindow *active = 0;
    for (index = 9; index >= 0; index--) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if (window->flags) {
            active = window;
            break;
        }
    }
    return (u8 *)active;
}

