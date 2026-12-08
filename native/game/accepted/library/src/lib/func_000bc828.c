#include "game/army_org.h"

void func_000bc828(s32 clear, s32 keep) {
    s32 i;
    for (i = 0; i < 0x1E; i++) {
        ArmyOrgSquad *p = &ARMY_ORG_WORKSPACE->squads[i];
        s32 v = p->flags;
        if ((keep & v) == 0) {
            p->flags = v & ~clear;
        }
    }
}
