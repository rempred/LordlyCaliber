#include "game/army_org.h"

s32 func_000bbadc(u8 *a, u8 *b) {
    s32 r;
    *a = 0;
    *b = 0;
    r = 0;
    if (ARMY_ORG_WORKSPACE->squad_count >= 0x1E) {
        *a = ARMY_ORG_WORKSPACE->squad_count - 0x1D;
        r = 1;
    }
    if (ARMY_ORG_WORKSPACE->member_count >= 0x60) {
        *b = ARMY_ORG_WORKSPACE->member_count - 0x5F;
        r = 1;
    }
    return r;
}
