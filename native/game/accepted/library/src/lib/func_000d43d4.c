#include "game/army_org.h"

void func_000d43d4(void) {
    g_army_org_workspace[0x10B9] = 2;
    (*(s32 *)((u8 *)(g_army_org_workspace) + (0x10BC))) = 0x309;
    (*(s16 *)((u8 *)(g_army_org_workspace) + (0x10C6))) = 1;
}
