#include "game/army_org.h"

static inline void ClearMemberFlag4(u16 sq) {
    s32 i;
    for (i = 0; i < 9; i++) {
        s32 o;
        u8 m;
        o = sq * sizeof(ArmyOrgSquad);
        m = ((ArmyOrgWorkspace *)(g_army_org_workspace + o + i))->squads[0].members[0];
        if (m != 0xFF) {
            o = m * sizeof(ArmyOrgMember);
            ((ArmyOrgWorkspace *)(g_army_org_workspace + o))->members[0].flags &= ~4;
        }
    }
}

void func_000b78ac(u16 sq) {
    ClearMemberFlag4(sq);
}
