#include "game/battle_clash.h"
#include "game/ovl_17_records.h"
#include "game/character_record.h"
#include "game/record_name_selection.h"

typedef struct { u8 id, count; } StockPreset;
typedef struct { u16 id; u8 reserved, count; } Stock;

extern s8 D_80196A58[], D_8019C510[];
extern s32 g_player_goth;
extern u8 D_80196AE9, g_character_roster_order[];
extern s8 D_8019C6C4[][2];
extern u8 D_8019C520[];
extern StockPreset D_8019C618[];
extern Stock g_item_inventory[];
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
    g_player_goth = 10000;
    D_80196AE9 = 0;
    for (i = 0; i < character_count; i++) {
        CharacterRecord56 *entry = &g_player_character_records[i];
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
        base = g_class_records[character->primary_class_id].related_class_id;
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
        character_init_stats_to_level(character, character->level);
        character_assign_name(0, i);
    }
    for (i = 0; i < character_count; i++) {
        g_character_roster_order[i] = i;
    }

    {
        u32 row;
        InitialStats *stats = D_8019C748;
        for (row = 0; row < 3; row++) {
            CharacterRecord *character = &g_player_character_records[D_8019C774[row]].record;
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
        hp = g_player_character_records[0].record.max_hp;
        g_player_soldier_pool.total_count = g_player_soldier_pool.reserve_count = 30;
        g_player_soldier_pool.max_hp = hp;
        for (reserve = 0; reserve < 120; reserve++) {
            g_player_soldier_pool.hp[reserve] = hp;
            g_player_soldier_pool.status_flags[reserve] = 0;
        }
    }
    func_0006d634(D_8019C520, 62);
    {
        s32 slot;
        StockPreset *stock = D_8019C618;
        for (slot = 0; slot < 6; slot++) {
            g_item_inventory[slot].id = stock[slot].id;
            g_item_inventory[slot].count = stock[slot].count;
        }
    }
    func_0006d7d8(D_8019C714, 5);
}
