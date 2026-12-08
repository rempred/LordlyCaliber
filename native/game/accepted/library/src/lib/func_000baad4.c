#include "game/army_org.h"

extern u8 g_character_roster_order[];
extern u8 D_80193BD1[][0x38];

u16 func_000baad4(void) {
    s32 n;
    s32 i;
    g_army_org_workspace[0x1A2E] = 0;
    n = 1;
    for (i = 1; i < ARMY_ORG_WORKSPACE->member_count; i++) {
        s32 id = g_character_roster_order[i];
        u8 *b;
        ArmyOrgWorkspace *g;
        if (id == 0 || D_80193BD1[id][0] == 0) {
            continue;
        }
        b = g_army_org_workspace;
        g = (ArmyOrgWorkspace *)(b + id * sizeof(ArmyOrgMember));
        if (!(g->members[0].flags & 8)) {
            (b + n)[0x1A2E] = id;
            n++;
        }
    }
    return n;
}
