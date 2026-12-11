#include "game/army_org_window.h"

void func_000b92ac(s16 index);

static inline s32 find_window_index(s32 id)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if ((window->flags & 1) && window->id == (u16)id) {
            return index;
        }
    }
    return -1;
}

void func_000b9234(s32 id)
{
    s16 index = find_window_index(id);
    if (index >= 0) {
        func_000b92ac(index);
    }
}

