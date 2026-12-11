#include "game/army_records.h"

typedef struct { u8 pad[24]; u16 hp; u8 tail[26]; } Record52;
typedef struct { u8 pad[24]; u16 hp; u8 tail[30]; } Record56;
typedef struct { u8 bytes[192]; } Record192;

extern Record52 g_scenario_character_records[];
extern Record56 g_player_character_records[];
extern Record192 g_map_unit_pool[];
extern u16 D_8019532C[];
extern u16 g_player_soldier_hp_table[];
extern void func_80093380(void *, int);
extern int stage_squad_get_movement_type(u8 *);

#define WORD(p, o) (*(u32 *)((p) + (o)))

/* Seed a runtime unit from its source record and check its members' HP. */
void map_unit_init_from_squad(int squad_source_index)
{
    SquadRecord *source_record;
    u8 *object;
    u32 flags = 0;
    int has_member_with_hp;
    int first_member_unavailable;
    int uses_scenario_roster;
    int member_slot;
    int member_index;
    int member_hp;

    source_record = &g_squad_records[squad_source_index];
    source_record->flags &= 0xFB;
    object = g_map_unit_pool[squad_source_index].bytes;
    func_80093380(object, 192);
    has_member_with_hp = 0;
    first_member_unavailable = 0;
    uses_scenario_roster = squad_source_index >= 30;
    if (source_record->flags & 1) {
        for (member_slot = 0; member_slot < 5; member_slot++) {
            u8 *member_entry = (u8 *)source_record + member_slot;
            member_index = member_entry[2];
            if (member_index != 0) {
                if (member_index >= 100) {
                    if (uses_scenario_roster)
                        member_hp = D_8019532C[member_index];
                    else
                        member_hp = g_player_soldier_hp_table[member_index];
                    if (member_hp != 0)
                        has_member_with_hp = 1;
                    else
                        member_entry[2] = 0;
                } else {
                    if (uses_scenario_roster)
                        member_hp = g_scenario_character_records[member_index].hp;
                    else
                        member_hp = g_player_character_records[member_index].hp;
                    if (member_hp != 0)
                        has_member_with_hp = 1;
                }
                if ((member_slot == 0) && (has_member_with_hp == 0))
                    first_member_unavailable = 1;
            }
        }
    }
    if (has_member_with_hp)
        flags |= 0x10;
    if (!first_member_unavailable)
        flags |= 0x100;
    flags |= 0x40020;
    if (!(source_record->flags & 0x80))
        flags |= 8;
    else
        flags &= ~0x20;
    /* Retail performs these ordered field resets after clearing the full object. */
    WORD(object, 0) = flags;
    object[4] = squad_source_index;
    WORD(object, 0x8) = 0;
    WORD(object, 0xc) = 0;
    WORD(object, 0x10) = 0;
    WORD(object, 0x14) = 0;
    WORD(object, 0x18) = 0;
    WORD(object, 0x1c) = 0;
    object[0x20] = 0;
    WORD(object, 0x24) = 0;
    WORD(object, 0x28) = 0;
    WORD(object, 0x2c) = 0;
    WORD(object, 0x30) = 0;
    WORD(object, 0x34) = 0;
    WORD(object, 0x38) = 0;
    WORD(object, 0x3c) = 0;
    WORD(object, 0x40) = 0;
    WORD(object, 0x44) = 0;
    WORD(object, 0x48) = 0;
    WORD(object, 0x4c) = 0;
    WORD(object, 0x50) = 0;
    WORD(object, 0x54) = 0;
    WORD(object, 0x58) = 0;
    WORD(object, 0x5c) = 0;
    WORD(object, 0x60) = 0;
    WORD(object, 0x64) = 0;
    WORD(object, 0x68) = 0;
    WORD(object, 0x6c) = 0;
    WORD(object, 0x70) = stage_squad_get_movement_type((u8 *)source_record);
    WORD(object, 0x74) = -1;
    WORD(object, 0x78) = 0;
    WORD(object, 0x7C) = -1;
    WORD(object, 0x80) = -1;
    WORD(object, 0x84) = -1;
    WORD(object, 0x88) = 0;
    WORD(object, 0x8C) = 0;
    object[0x90] = 0;
    object[0x91] = 0;
    object[0x92] = 0;
    WORD(object, 0x94) = 0;
    object[0x98] = 0;
    *(float *)(object + 0x9C) = -1.0f;
    WORD(object, 0xa0) = 0;
    WORD(object, 0xa4) = 0;
    WORD(object, 0xa8) = 0;
    WORD(object, 0xac) = 0;
    WORD(object, 0xb0) = 0;
    object[0xB4] = 0;
    object[0xB5] = 0xFF;
    *(u16 *)(object + 0xB6) = 0;
    object[0xb8] = 0;
    object[0xb9] = 0;
    object[0xba] = 0;
    object[0xbb] = 0;
    object[0xbc] = 0;
    object[0xbd] = 0;
    object[0xbe] = 0;
    object[0xbf] = 0;
}
