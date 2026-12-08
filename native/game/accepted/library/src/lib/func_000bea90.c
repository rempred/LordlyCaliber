#include "game/army_org.h"

extern u8 D_80193BD1[][0x38];

u8 func_000bea90(u8 l) {
    u8 *b = g_army_org_workspace;
    u8 *g = b + l * (s32)sizeof(ArmyOrgSquad);
    u8 id = ((ArmyOrgWorkspace *)(g + ((ArmyOrgWorkspace *)g)->squads[0].leader))->squads[0].members[0];
    u8 r = 0;
    if (id >= 100 || id == 0) {
    } else {
        u8 c = D_80193BD1[id][0];
        if ((u8)(c - 0x51) < 3) {
            r = 1;
        } else if (c == 0xA3) {
            r = 1;
        }
    }
    return r;
}
