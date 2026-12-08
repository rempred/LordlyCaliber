#include "game/army_org.h"

void func_000bc7e4(s32 clear, s32 keep) {
    s32 i;
    for (i = 0; i < 0xDC; i++) {
        u8 *p = &ARMY_ORG_WORKSPACE->members[i].flags;
        s32 v = *p;
        if ((keep & v) == 0) {
            *p = v & ~clear;
        }
    }
}
