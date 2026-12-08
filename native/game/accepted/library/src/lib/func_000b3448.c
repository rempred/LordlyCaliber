#include "game/army_org.h"

s32 func_000b3448(u16 row) {
    s32 i = 0;
    s32 n = 0;
    ArmyOrgWorkspace *m = ARMY_ORG_WORKSPACE;
    u8 *r;
    r = (u8 *)m + row * sizeof(m->squads[0]);
loop:
    n += ((ArmyOrgWorkspace *)(r + i))->squads[0].members[0] != 0xFF;
    i++;
    if (i < 9) {
        goto loop;
    }
    return n;
}
