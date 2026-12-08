#include "game/army_org.h"

void bzero(void *p, s32 n);

u8 func_000da69c(void) {
    u8 used[6];
    s32 i;
    bzero(used, 6);
    for (i = 0; i < 10; i++) {
        ArmyOrgLegion *sq = &ARMY_ORG_WORKSPACE->legions[i];
        if (sq->count != 0 && sq->number != 0) {
            used[sq->number - 1] = 1;
        }
    }
    for (i = 0; i < 6; i++) {
        if (used[i] == 0) {
            break;
        }
    }
    return i + 1;
}
