#include "game/army_org.h"

s32 func_000ab040(s32 k) {
    ArmyOrgSquad *p = &ARMY_ORG_WORKSPACE->squads[k];
    s32 r;
    if ((p->reserved_0E[0] & p->reserved_0E[1] & p->reserved_0E[2]) == 0xF) {
        if ((p->reserved_0E[3] & p->reserved_0E[4] & p->reserved_0E[5]) == 0xF) {
            r = (p->reserved_0E[9] | p->reserved_0E[10] | p->reserved_0E[11] | p->reserved_0E[12] | p->reserved_0E[13] | p->reserved_0E[14]) != 0;
        } else {
            r = 3;
        }
    } else {
        r = 4;
        if ((p->reserved_0E[3] & p->reserved_0E[4] & p->reserved_0E[5]) == 0xF) {
            r = 2;
        }
    }
    return r;
}
