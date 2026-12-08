#include "game/army_org.h"

void func_000b745c(void) {
    ArmyOrgLegion *b = &ARMY_ORG_WORKSPACE->legions[10];
    s32 i;
    u8 s;
    for (i = 0; i < 5; i++) {
        s = b->squads[i];
        if (s != 0xFF) {
            ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[s];
            q->flags &= 0xFD;
        }
    }
}
