#include "game/army_org.h"

void func_000da77c(void) {
    s32 i;
    for (i = 0; i < 0x1E; i++) {
        ArmyOrgSquad *g = &ARMY_ORG_WORKSPACE->squads[i];
        if (g->leader != 0xFF && g->legion == 10) {
            g->legion = 0xFF;
            g->flags &= 0xF7;
        }
    }
}
