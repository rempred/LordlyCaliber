#include "game/army_org.h"

u8 func_000da66c(void) {
    s32 i;
    for (i = 0; i < 10; i++) {
        if (ARMY_ORG_WORKSPACE->legions[i].count == 0) {
            break;
        }
    }
    return i;
}
