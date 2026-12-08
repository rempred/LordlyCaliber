#include "game/army_org.h"

void bzero(void *p, s32 n);

u8 func_000b8634(void) {
    u8 used[30];
    s32 i;
    bzero(used, 30);
    for (i = 0; i < 30; i++) {
        ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[i];
        if (q->leader != 0xFF) {
            used[q->number - 1] = 1;
        }
    }
    for (i = 0; i < 30; i++) {
        if (used[i] == 0) {
            break;
        }
    }
    return i + 1;
}
