#include "game/ovl_17_records.h"
#include "game/character_record.h"
#include "game/record_name_selection.h"

typedef struct {
    u8 number;
    u8 active;
    u8 members[5];
    u8 positions[5];
    u8 reserved[12];
    u8 movement;
} UnitPlacement;

extern UnitPlacement D_801971F0[];

s32 func_00040f88(u8 first, u8 second, u8 third, u8 fourth, u8 fifth);

typedef struct { u8 id, count; } StockPreset;
typedef struct { u16 id; u8 reserved, count; } Stock;
typedef struct {
    u8 count, available;
    u16 hp, hp_list[120];
    u8 flags[120];
} Reserve;

extern s8 D_80196A58[], D_8019C510[];
extern s32 D_80196A6C;
extern u8 D_80196AE9, D_80197710[];
extern s8 D_8019C624[][2];
extern Reserve D_80190F80;
extern u8 D_8019C520[];
extern StockPreset D_8019C618[];
extern Stock D_80193AC0[];
extern MemberPlacement D_8019C668[][5];

s8 *func_0002C950(s8 *destination, s8 *source);
typedef struct { u8 field, units[5]; } UnitList;
typedef struct { UnitList rows[2]; } UnitLists;
typedef struct { u8 number, active, units[5], pad, field, movement, size; } Group;
extern UnitLists D_8019C8C4;
extern Group D_801969B8[];

void func_0006d96c(void)
{
    /* KMC shares the current unit index and the resulting group size. */
    u32 unit_or_size;
    s32 i;
    s32 character_count;
    s32 preset_index;
    u16 hp;

    func_0006d3d0();
    func_0002C950(D_80196A58, D_8019C510);
    character_count = 35;
    preset_index = 0;
    D_80196A6C = 10000;
    D_80196AE9 = 1;
    for (i = 0; i < character_count; i++) {
        CharacterRecord56 *entry = &D_80193BC0[i];
        CharacterRecord *character = &entry->record;
        s32 level;
        u8 base;

        if (i == 0) {
            character->primary_class_id = 1;
            level = 5;
        } else {
            s8 *preset = D_8019C624[preset_index];
            character->primary_class_id = (u8)preset[0];
            level = (s8)preset[1] + 20;
            preset_index++;
        }
        base = g_func_0019554C_class_records[character->primary_class_id].related_class_id;
        if (base == 0) {
            base = character->primary_class_id;
        }
        character->level = level;
        character->secondary_class_id = base;
        entry->field_34 = i;
        character->equipment_slot_0 = 0;
        character->equipment_slot_1 = 0;
        character->equipment_slot_2 = 0;
        character->equipment_slot_3 = 0;
        func_0004501C(character, character->level);
        func_00041c20(0, i);
    }
    for (i = 0; i < character_count; i++) {
        D_80197710[i] = i;
    }

    {
        s32 reserve;
        hp = D_80193BC0[0].record.max_hp;
        D_80190F80.count = D_80190F80.available = 50;
        D_80190F80.hp = hp;
        for (reserve = 0; reserve < 120; reserve++) {
            D_80190F80.hp_list[reserve] = hp;
            D_80190F80.flags[reserve] = 0;
        }
    }
    func_0006d634(D_8019C520, 62);
    {
        s32 slot;
        StockPreset *stock = D_8019C618;
        for (slot = 0; slot < 6; slot++) {
            D_80193AC0[slot].id = stock[slot].id;
            D_80193AC0[slot].count = stock[slot].count;
        }
    }
    func_0006d7d8(D_8019C668, 9);

    {
        UnitLists lists = D_8019C8C4;
        u8 movement[5];
        s32 group;
        s32 group_count = 2;
        for (group = 0; group < group_count; group++) {
            u32 slot;

            D_801969B8[group].number = group + 1;
            D_801969B8[group].active = 1;
            D_801969B8[group].field = lists.rows[group].field;
            for (slot = 0; slot < 5; slot++) {
                unit_or_size = lists.rows[group].units[slot];
                if (unit_or_size == 255) {
                    movement[slot] = 0;
                } else {
                    movement[slot] = D_801971F0[unit_or_size].movement;
                }
                D_801969B8[group].units[slot] = unit_or_size;
            }
            D_801969B8[group].movement = func_00040f88(movement[0], movement[1], movement[2], movement[3], movement[4]);
            {
                u32 pos;
                unit_or_size = 11;
                for (pos = 0; pos < 5; pos++) {
                    unit_or_size -= D_801969B8[group].units[pos] == 255;
                }
            }
            D_801969B8[group].size = unit_or_size;
        }
    }
}
