#include "game/army_org.h"

extern u8 D_801EF474[];
extern s8 D_801EF480[];

u8 func_000c23dc(u8 m) {
    u8 *st = g_army_org_workspace;
    s32 n = 0;
    u8 pos = st[0x19B];
    u16 sq = (*(u16 *)((u8 *)(st) + (0x18C)));
    if (pos < 9) {
        s32 k;
        ArmyOrgSquad *q = &((ArmyOrgWorkspace *)st)->squads[sq];
        u8 mask = D_801EF474[pos];
        for (k = 0; k < 8; k++) {
            if ((mask >> k) & 1) {
                u8 c = q->members[pos + D_801EF480[k]];
                if ((c != 0xFF) & (c != m)) {
                    n++;
                    break;
                }
            }
        }
    }
    return n;
}
