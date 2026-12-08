#include "game/army_org.h"

u16 func_000bacec(void);

void func_000b6eac(u8 *sq) {
    ArmyOrgLegion *legion = (ArmyOrgLegion *)sq;
    ArmyOrgSquad *m;
    u8 *p;
    s32 i;
    s32 j;
    s32 n;
    u8 c;
    n = 1;
    m = &ARMY_ORG_WORKSPACE->squads[legion->squads[0]];
    for (i = 0; i < 9; i++) {
        c = m->members[i];
        n += (c != 0xFF) & (c >= 100);
        if (c != 0xFF) {
            p = g_army_org_workspace + (c * sizeof(ArmyOrgMember) + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members));
            *p &= 0xDF;
        }
    }
    legion->capacity = n;
    for (j = 4; n < legion->count && j != 0; j--) {
        c = legion->squads[j];
        if (c != 0xFF) {
            m = &ARMY_ORG_WORKSPACE->squads[c];
            if (m->flags & 8) {
                ARMY_ORG_WORKSPACE->independent_squads++;
            }
            m->flags = 0;
            m->legion = 0xFF;
            legion->squads[j] = 0xFF;
            legion->count--;
        }
    }
    func_000bacec();
}
