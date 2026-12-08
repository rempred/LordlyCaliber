#include "game/army_org.h"

extern u8 D_801EF474[];
extern s8 D_801EF480[];

u8 func_000c2330(u16 sq, u8 m, u8 pos) {
    s32 n = 0;
    if (pos < 9) {
        s32 k;
        u8 mask = D_801EF474[pos];
        ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[sq];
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
