#include "game/army_org_window.h"

void func_000B8DE0(void)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ARMY_ORG_WINDOWS->windows[index].flags = 0;
    }
    ARMY_ORG_WINDOWS->count = 0;
}

