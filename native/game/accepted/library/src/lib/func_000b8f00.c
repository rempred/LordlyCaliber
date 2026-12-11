#include "game/army_org_window.h"

extern void *resource_free(void *pointer);

void func_000b8f00(u8 *slot)
{
    ArmyOrgWindowList *windows;
    u16 id = ((ArmyOrgWindow *)slot)->id;
    if ((id == 0x100) | (id == 5)) {
        resource_free(((ArmyOrgWindow *)slot)->data);
    }
    ((ArmyOrgWindow *)slot)->flags = 0;
    windows = ARMY_ORG_WINDOWS;
    ((ArmyOrgWindow *)slot)->pending = 0;
    ((ArmyOrgWindow *)slot)->callback = 0;
    windows->count--;
}
