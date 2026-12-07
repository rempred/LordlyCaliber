#include "game/ovl_17_records.h"
#include "game/character_record.h"
#include "game/record_name_selection.h"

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
extern s8 D_8019C6C4[][2];
extern Reserve D_80190F80;
extern u8 D_8019C520[];
extern StockPreset D_8019C618[];
extern Stock D_80193AC0[];
extern MemberPlacement D_8019C714[][5];

s8 *func_0002C950(s8 *destination, s8 *source);
typedef struct {
    u8 element, alignment;
    u16 strength, vitality, intelligence, mentality, agility, dexterity;
} InitialStats;
extern InitialStats D_8019C748[];
extern s32 D_8019C774[];

void func_0006dcc4(void)
{
    s32 i;
    s32 character_count;
    s32 preset_index;
    u16 hp;

    func_0006d3d0();
    func_0002C950(D_80196A58, D_8019C510);
    character_count = 41;
    preset_index = 0;
    D_80196A6C = 10000;
    D_80196AE9 = 0;
    for (i = 0; i < character_count; i++) {
        CharacterRecord56 *entry = &D_80193BC0[i];
        CharacterRecord *character = &entry->record;
        s32 level;
        u8 base;

        if (i == 0) {
            character->primary_class_id = 1;
            level = 5;
        } else {
            s8 *preset = D_8019C6C4[preset_index];
            character->primary_class_id = (u8)preset[0];
            level = (s8)preset[1] + 7;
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
        u32 row;
        InitialStats *stats = D_8019C748;
        for (row = 0; row < 3; row++) {
            CharacterRecord *character = &D_80193BC0[D_8019C774[row]].record;
            character->element = stats[row].element;
            character->alignment = stats[row].alignment;
            character->strength = stats[row].strength;
            character->vitality = stats[row].vitality;
            character->intelligence = stats[row].intelligence;
            character->mentality = stats[row].mentality;
            character->agility = stats[row].agility;
            character->dexterity = stats[row].dexterity;
        }
    }

    {
        s32 reserve;
        hp = D_80193BC0[0].record.max_hp;
        D_80190F80.count = D_80190F80.available = 30;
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
    func_0006d7d8(D_8019C714, 5);
}
