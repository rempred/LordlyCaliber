#include "game/army_org.h"

u8 func_000bf728(u8 l, u8 m, u8 slot) {
    u8 r = 0;
    s32 i;
    ArmyOrgSquad *g = &ARMY_ORG_WORKSPACE->squads[l];
    for (i = 0; i < 9; i++) {
        if (g->members[i] == m) {
            r++;
            break;
        }
    }
    return r;
}
