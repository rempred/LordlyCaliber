#include "game/army_org.h"

u16 func_000bd0d8(u16 m) {
    u8 *b = g_army_org_workspace;
    ArmyOrgWorkspace *g = (ArmyOrgWorkspace *)(b + m * sizeof(ArmyOrgSquad));
    u8 sq = g->squads[0].legion;
    ArmyOrgLegion *s = &((ArmyOrgWorkspace *)b)->legions[sq];
    s32 i;
    if (sq != 0xFF) {
        for (i = 0; i < 9; i++) {
            if (s->squads[i] == m) {
                return i;
            }
        }
    }
    return 0xFF;
}
