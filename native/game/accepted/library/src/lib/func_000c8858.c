#include "game/army_org.h"

u8 func_000c7d6c(u8 l);
void func_000c8858(u16 squad) {
    u8 l = (u8)squad;
    u8 *s = g_army_org_workspace;
    if (s[0x9A] == 1) {
        s[0xA2] = 0;
        if (l >= 0x80) {
            g_army_org_workspace[0x10B8] = 1;
        } else {
            g_army_org_workspace[0x10B8] = func_000c7d6c(l) != 0;
        }
    } else if ((*(s32 *)((u8 *)(s) + (0x1BD4))) == 11 || ((*(s32 *)((u8 *)(s) + (0x1BD4))) == 9 && (*(u16 *)((u8 *)(s) + (0x182))) == 1)) {
        s[0xA2] = 0;
        if (l >= 0x80) {
            g_army_org_workspace[0x10B8] = 1;
        } else {
            g_army_org_workspace[0x10B8] = func_000c7d6c(l) != 0;
        }
    } else {
        g_army_org_workspace[0x10B8] = 0;
    }
}
