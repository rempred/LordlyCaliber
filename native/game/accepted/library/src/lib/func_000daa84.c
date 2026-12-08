#include "game/army_org.h"

void func_000daa84(u8 sq, u8 k) {
    ArmyOrgLegion *e = &ARMY_ORG_WORKSPACE->legions[sq];
    ArmyOrgSquad *g = &ARMY_ORG_WORKSPACE->squads[e->squads[k]];
    s32 i;
    for (i = 0; i < 9; i++) {
        u8 m = g->members[i];
        if (m != 0xFF) {
            u8 *p = g_army_org_workspace + (m * sizeof(ArmyOrgMember) + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members));
            *p &= 0xDF;
        }
    }
}
