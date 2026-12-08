#include "game/army_org.h"

extern u8 g_character_roster_order[];
extern u8 D_80193BD1[][0x38];

u16 func_000bab6c(void) {
    s32 n;
    s32 i;
    g_army_org_workspace[0x1A2E] = 0;
    n = 1;
    for (i = 1; i < ARMY_ORG_WORKSPACE->member_count; i++) {
        s32 id = g_character_roster_order[i];
        if (id != 0 && D_80193BD1[id][0] != 0) {
            (g_army_org_workspace + n)[0x1A2E] = id;
            n++;
        }
    }
    return n;
}
