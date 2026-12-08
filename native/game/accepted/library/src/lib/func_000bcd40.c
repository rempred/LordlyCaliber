#include "game/army_org.h"

u8 func_000bea90(u8 l);

u16 func_000bcd40(void) {
    s32 i;
    s32 n;
    for (i = 0, n = 0; i < 0x1E; i++) {
        ArmyOrgSquad *g = &ARMY_ORG_WORKSPACE->squads[i];
        if (g->leader != 0xFF) {
            if (func_000bea90(i) != 0) {
                g->flags |= 0x80;
            } else {
                n++;
            }
        }
    }
    return n;
}
