#include "game/army_org.h"

u16 func_000c4324(void) {
    s32 i;
    s32 n;
    for (i = 0, n = 0; i < 0x1E; i++) {
        ArmyOrgSquad *g = &ARMY_ORG_WORKSPACE->squads[i];
        if (g->leader != 0xFF) {
            if (g->flags & 0x10) {
                g->flags |= 0x80;
            } else {
                n++;
            }
        }
    }
    return n;
}
