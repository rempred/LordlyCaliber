#include "game/army_org.h"

extern u8 g_character_roster_order[];

u8 func_000babf0(u8 id) {
    s32 i;
    for (i = 0; i < ARMY_ORG_WORKSPACE->member_count; i++) {
        if (g_character_roster_order[i] == id) {
            return i;
        }
    }
    return 0xFF;
}
