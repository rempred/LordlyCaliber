#include "game/army_org_window.h"
#include "common/bcopy.h"

void func_000b92ac(s16 index);

static inline s32 find_unused_window(void)
{
    s32 index;
    for (index = 0; index < 10; index++) {
        ArmyOrgWindow *window = &ARMY_ORG_WINDOWS->windows[index];
        if (!window->flags) {
            return index;
        }
    }
    return -1;
}

void func_000b8f6c(const void *source)
{
    s16 index = find_unused_window();
    if (index >= 0) {
        memcpy(source, &ARMY_ORG_WINDOWS->windows[index], sizeof(ArmyOrgWindow));
        ARMY_ORG_WINDOWS->windows[index].id = 1;
        func_000b92ac(index);
    }
}
