#include "game/army_org.h"

u8 func_000b8600(void) {
    ArmyOrgWorkspace *st = ARMY_ORG_WORKSPACE;
    s32 i;
    for (i = 0; i < 30; i++) {
        if (st->squads[i].leader == 0xFF) {
            break;
        }
    }
    return i;
}
