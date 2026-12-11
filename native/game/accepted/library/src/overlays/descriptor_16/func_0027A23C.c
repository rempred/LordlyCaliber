#include "game/ovl16_members.h"

s32 func_0027A23C(s16 slot)
{
    u8 *primary = 0;
    u8 *secondary = 0;
    s16 member;
    SquadRecord *squad;
    u8 encoded;

    if (D_8022D150[slot] == 0) {
        return -1;
    }
    squad = &g_squad_records[g_battle_side0_source.squad_index];
    encoded = squad->members[slot];
    if (encoded < 100) {
        member = 0;
    } else {
        member = encoded - 99;
    }
    if (member == 0) {
        primary = D_8022D150[slot];
    } else {
        secondary = D_8022D150[slot];
    }
    if (primary != 0) {
        if (*(u16 *)(primary + 0x18) == 0) {
            return 1;
        }
        if (primary[0x33] & 4) {
            return 2;
        }
    } else if (secondary != 0 && ((secondary + member)[0xF3] & 4)) {
        return 2;
    }
    return 0;
}
