typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed short s16;
typedef signed int s32;

typedef struct SquadRecord {
    u8 number;
    u8 flags;
    u8 members[5];
    u8 positions[5];
    u8 field_0C;
    u8 items[10];
    u8 field_17;
    u8 field_18;
} SquadRecord;

typedef struct LegionRecord {
    u8 number;
    u8 flags;
    u8 squads[5];
    u8 field_07;
    u8 formation;
    u8 move_type;
    u8 field_0A;
} LegionRecord;

typedef struct CharacterRecord {
    u8 name[0x11];
    u8 primary_class_id;
    u8 secondary_class_id;
    u8 level;
    u8 gender;
    u8 field_15;
    u16 max_hp;
    u16 hp;
    u8 element;
    u8 alignment;
    u16 strength;
    u16 vitality;
    u16 intelligence;
    u16 mentality;
    u16 agility;
    u16 dexterity;
    u8 luck;
    u8 field_29;
    u16 equipment_slot_0;
    u16 equipment_slot_1;
    u16 equipment_slot_2;
    u16 equipment_slot_3;
    u8 fatigue;
    u8 status_flags;
} CharacterRecord;

typedef struct CharacterRecord56 {
    CharacterRecord record;
    u8 field_34;
    u8 experience;
    u8 field_36;
    u8 field_37;
} CharacterRecord56;

typedef char CharacterRecord56_size[(sizeof(CharacterRecord56) == 0x38) ? 1 : -1];

#include "world_day_night_config.h"

extern SquadRecord g_squad_records[];
extern LegionRecord g_legion_records[];
extern CharacterRecord56 g_player_character_records[];
extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
extern s32 func_00040FF4(s32, s32);
extern void func_8016F11C(CharacterRecord *, u8);
extern void inventory_recount_equipped(void);

void func_0007e2e4(void)
{
    u32 i, total, count, third, avg;
    u8 *p, *q;
    CharacterRecord *row;

    p = &g_legion_records[0].flags;
    q = &g_squad_records[0].flags;
    for (i = 0; i < 30; i++, p += 11, q += 25) {
        if (i < 10)
            *p &= 1;
        *q &= 3;
    }

    total = 0;
    count = 0;
    row = &g_player_character_records[1].record;
    for (i = 99; i; i--, row = (CharacterRecord *)((u8 *)row + 56)) {
        if (row->primary_class_id) {
#if LC_WORLD_REVERT_COUNT > 0
            const u8 *rp = lc_world_revert_pairs;
            const u8 *end = rp + LC_WORLD_REVERT_COUNT * 2;
            do {
                u8 f = rp[0], t = rp[1];
                rp += 2;
                if (row->secondary_class_id == f)
                    row->secondary_class_id = t;
                if (row->primary_class_id == f)
                    row->primary_class_id = t;
            } while (rp < end);
#endif
            if (row->hp)
                row->hp = row->max_hp;
            row->fatigue = 0;
            row->status_flags &= 2;
            total += row->level;
            count++;
        }
    }

    avg = 0;
    if (count)
        while (total >= count) {
            total -= count;
            avg++;
        }
    func_8016F11C(&g_player_character_records[0].record, (u8)avg);
    total = g_player_character_records[0].record.hp;
    third = 0;
    while (total >= 3) {
        total -= 3;
        third++;
    }
    g_player_soldier_hp_table[99] = g_player_character_records[0].record.max_hp;
    for (i = 100; i < 220; i++) {
        u32 rank = (u8)func_00040FF4(0, i);
        u16 val = g_player_character_records[0].record.max_hp;
        if (rank < 3)
            val = (u16)(third * rank);
        g_player_soldier_hp_table[i] = val;
        D_80191010[i] = 0;
    }
    inventory_recount_equipped();
}
