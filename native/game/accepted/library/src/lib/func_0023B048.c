#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"

extern u8 D_801936AC, D_801936E0, D_801936A7;
extern u16 D_801953F2;
void memset_00023780(void *destination, int count);

void func_0023B048(void)
{
    int previous_group = g_battle_side1_source.squad_index;
    int level = D_801936AC;
    unsigned group;
    int offset;
    unsigned index;
    int member_index;
    SquadRecord *squad;
    CharacterRecord *character;

    for (group = 49, offset = 49 * 25; group >= 30; group--, offset -= 25) {
        if (!(*(u8 *)(0x80190000 + offset + 0x71F1) & 1))
            break;
    }
    if (D_801936E0 && D_801936A7 == 63)
        level += 15;
    g_battle_side1_source.squad_index = group;
    squad = &g_squad_records[(u8)group];
    memset_00023780(squad, 25);
    squad->flags = 0x81;
    if (previous_group == 1) {
        for (index = 0; index < 120; index++)
            if (!(((u8 *)0x801954E4)[index] & 1))
                break;
        ((u16 *)0x801953F4)[index] = D_801953F2;
        ((u8 *)0x801954E4)[index] = 1;
        member_index = index + 100;
    } else {
        for (character = g_scenario_character_records + 1; character->primary_class_id; character++)
            ;
        character_build_from_class(character, previous_group, level, 0, 0);
        member_index = character - g_scenario_character_records;
    }
    squad->members[1] = member_index;
    if (D_801936E0) {
        if (D_801936A7 == 63)
            squad->positions[1] = 7;
        else
            squad->positions[1] = 4;
    } else {
        squad->positions[1] = 4;
    }
}
