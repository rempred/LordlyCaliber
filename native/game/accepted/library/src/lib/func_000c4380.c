#include "game/army_org.h"

u16 func_000c4380(void) {
    s32 i;
    s32 n;
    for (i = 0, n = 0; i < 6; i++) {
        ArmyOrgLegion *g = &ARMY_ORG_WORKSPACE->legions[i];
        if (g->count != 0) {
            if (g->flags & 0x10) {
                g->flags |= 0x80;
            } else {
                n++;
            }
        }
    }
    return n;
}
