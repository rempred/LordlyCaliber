#include "game/army_org.h"

void func_000c43d8(u8 l) {
    s32 i = 0;
    s32 o = l * (s32)sizeof(ArmyOrgSquad);
    for (; i < 9; i++) {
        u8 *b = g_army_org_workspace;
        u8 m = ((ArmyOrgWorkspace *)(b + o + i))->squads[0].members[0];
        if ((m != 0) & (m != 0xFF)) {
            s32 o2 = m * (s32)sizeof(ArmyOrgMember) + (s32)ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members);
            (b + o2)[0] |= 0x20;
        }
    }
}
