#include "game/army_org.h"

u8 func_000c1578(u16 l, u16 k);
u8 army_org_validate_member_move(void);
void func_000c8490(void) {
    u8 *s = g_army_org_workspace;
    u8 r;
    if (s[0x9A] == 0 && func_000c1578((*(u16 *)((u8 *)(s) + (0x18C))), (*(u16 *)((u8 *)(s) + (0x19A)))) == 0xFF) {
        r = 1;
    } else if (g_army_org_workspace[0x9A] != 1) {
        r = 0;
    } else {
        r = army_org_validate_member_move() != 0;
    }
    g_army_org_workspace[0x10B8] = r;
}
