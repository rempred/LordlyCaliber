#include "game/army_org.h"

void func_000bc86c(s32 clear, s32 keep) {
    s32 i;
    for (i = 0; i < 0xA; i++) {
        ArmyOrgLegion *p = &ARMY_ORG_WORKSPACE->legions[i];
        s32 v = p->flags;
        if ((keep & v) == 0) {
            p->flags = v & ~clear;
        }
    }
}
