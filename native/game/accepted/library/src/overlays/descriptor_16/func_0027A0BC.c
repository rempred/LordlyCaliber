#include "game/ovl16_members.h"

extern u8 D_80193BD3;
extern s32 D_8022C5CC[];

s32 func_0027A0BC(s16 slot)
{
    u8 *primary = 0;
    u8 *secondary = 0;
    s16 member;
    SquadRecord *squad;
    u8 encoded;
    s16 level = 0;
    s32 amount = 0;
    s32 rate = 0;
    s32 remainder;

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
        if (primary[0x33] & 4) {
            rate = 4;
        }
        if (*(u16 *)(primary + 0x18) == 0) {
            rate = 27;
        }
        level = primary[0x11];
        amount = primary[0x13];
    } else if (secondary != 0) {
        if ((secondary + member)[0xF3] & 4) {
            rate = 4;
        }
        level = 1;
        amount = D_80193BD3;
    }
    if (rate == 0) {
        return 0;
    }
    if (level > 0) {
        level--;
    }
    rate = D_8022C5CC[level] * (amount + rate);
    remainder = rate % 10;
    if (remainder >= 5) {
        rate -= remainder;
        return rate + 10;
    }
    return rate - remainder;
}
