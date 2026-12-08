#include "game/army_org.h"

extern u8 D_801EF474[];
extern s8 D_801EF480[];

u8 func_000c248c(u8 m) {
    u8 *st = g_army_org_workspace;
    s32 n = 0;
    s32 k;
    ArmyOrgSquad *q;
    s32 pos;
    u8 mask;
    u8 c;
    q = &((ArmyOrgWorkspace *)st)->squads[*(u16 *)((u8 *)(st) + (0x18C))];
    pos = (*(u16 *)((u8 *)(st) + (0x19C)));
    mask = D_801EF474[pos];
    for (k = 0; k < 8; k++) {
        if ((mask >> k) & 1) {
            c = q->members[pos + D_801EF480[k]];
            if (c != 0xFF && c != m) {
                n++;
                break;
            }
        }
    }
    return n;
}
