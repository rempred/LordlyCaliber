#include "game/army_org.h"

static inline void ClearMemberFlag20(u8 u) {
    s32 k;
    for (k = 0; k < 9; k++) {
        s32 o;
        u8 m;
        o = u * sizeof(ArmyOrgSquad);
        m = ((ArmyOrgWorkspace *)(g_army_org_workspace + o + k))->squads[0].members[0];
        if (m != 0xFF) {
            o = m * sizeof(ArmyOrgMember);
            ((ArmyOrgWorkspace *)(g_army_org_workspace + o))->members[0].flags &= ~0x20;
        }
    }
}

void func_000b726c(u16 r, u16 c) {
    ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[r];
    ArmyOrgLegion *cell = (ArmyOrgLegion *)((u8 *)row + c);
    u8 u = cell->squads[0];
    s32 off;
    u8 t;
    if (u == 0xFF) {
        return;
    }
    off = u * sizeof(ArmyOrgSquad);
    ((ArmyOrgWorkspace *)(g_army_org_workspace + off))->squads[0].flags = 0;
    ((ArmyOrgWorkspace *)(g_army_org_workspace + off))->squads[0].legion = 0xFF;
    cell->squads[0] = 0xFF;
    ARMY_ORG_WORKSPACE->independent_squads++;
    if ((u16)(c - 1) < 2) {
        t = cell->squads[2];
        cell->squads[2] = 0xFF;
        cell->squads[0] = t;
    }
    row->count--;
    ClearMemberFlag20(u);
}
