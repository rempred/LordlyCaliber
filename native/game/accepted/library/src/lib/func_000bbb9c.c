#include "game/army_org.h"

u8 func_000bbb9c(u8 sq) {
    u8 n = 0;
    s32 i;
    ArmyOrgLegion *s = &ARMY_ORG_WORKSPACE->legions[sq];
    for (i = 0; i < 5; i++) {
        if (s->squads[i] != 0xFF) {
            n++;
        }
    }
    return n;
}
