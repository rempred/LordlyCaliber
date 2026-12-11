#include "game/ovl16_members.h"
#include "game/combat_selector.h"

typedef struct {
    u8 *entries[3];
    u8 unk0C[0x14];
    u16 value20;
    u8 unk22[0x1E];
    s32 flags;
} SlotRecord;

extern SlotRecord *D_8022D134[];

void func_0027A320(s16 slot)
{
    u8 *primary = 0;
    u8 *secondary = 0;
    s16 member;
    SquadRecord *squad;
    u8 encoded;
    SlotRecord *record;
    s16 index;

    if (D_8022D150[slot] == 0) {
        return;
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
    record = D_8022D134[slot];
    if (primary != 0) {
        if (*(u16 *)(primary + 0x18) == 0) {
            *(u16 *)(primary + 0x18) = 1;
            record->value20 = 1;
        }
        if (primary[0x33] & 4) {
            primary[0x33] &= ~4;
            record->flags &= ~2;
        }
    } else if (secondary != 0 && ((secondary + member)[0xF3] & 4)) {
        (secondary + member)[0xF3] &= ~4;
        record->flags &= ~2;
    }
    for (index = 0; (u16)index < 3; index++) {
        if (record->entries[index] != 0) {
            func_001F0E64((Func001F0E64Record *)(record->entries[index] + 0x44), 0x25);
        }
    }
}
