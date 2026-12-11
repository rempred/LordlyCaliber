#include "game/army_org.h"

u8 func_000c1578(u16 l, u16 k);
u8 army_org_validate_member_move(void);
s32 func_000c7d00(void) {
    u8 *s = g_army_org_workspace;
    if (s[0x9A] == 0) {
        if (func_000c1578((*(u16 *)((u8 *)(s) + (0x18C))), (*(u16 *)((u8 *)(s) + (0x19A)))) == 0xFF) {
            return 1;
        }
    }
    if (g_army_org_workspace[0x9A] != 1) {
        return 0;
    }
    return army_org_validate_member_move() != 0;
}
