#include "game/army_org.h"

u8 func_000c7d6c(u8 l);
void func_000c8438(u8 l) {
    g_army_org_workspace[0xA2] = 0;
    if (l >= 0x80) {
        g_army_org_workspace[0x10B8] = 1;
    } else {
        g_army_org_workspace[0x10B8] = func_000c7d6c(l) != 0;
    }
}
