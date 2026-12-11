#include "game/battle_roster_types.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int s32;

s32 battle_actor_is_side_zero(void *record);

void battle_actor_shift_back_row(void *record)
{
    u32 index;
    s32 mode;
    u8 *cursor;
    u8 *entry;

    mode = battle_actor_is_side_zero(record);
    index = 0;
    if (mode != 0) {
        ((BattleRosterRecord *)record)->formation_row += 1;
        *(s32 *)((u8 *)record + 0x5C) += 0x26;
        cursor = record;
        do {
            entry = *(u8 **)cursor;
            index++;
            if (entry != 0) {
                *(u16 *)(entry + 0x1C) += 0x26;
                entry = *(u8 **)cursor;
                *(u16 *)(entry + 0x28) = *(u16 *)(entry + 0x1C);
            }
            cursor += 4;
        } while (index < 3);
    } else {
        ((BattleRosterRecord *)record)->formation_row -= 1;
        *(s32 *)((u8 *)record + 0x5C) -= 0x26;
        cursor = record;
        do {
            entry = *(u8 **)cursor;
            index++;
            if (entry != 0) {
                *(u16 *)(entry + 0x1C) -= 0x26;
                entry = *(u8 **)cursor;
                *(u16 *)(entry + 0x28) = *(u16 *)(entry + 0x1C);
            }
            cursor += 4;
        } while (index < 3);
    }
}
