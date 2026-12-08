#include "game/character_record.h"

u16 func_00153898(s32 alternate, s32 member, u8 stat)
{
    CharacterRecord *character;
    u16 value;
    u8 raw = member;
    u8 index = raw < 100 ? raw : 0;

    if ((u8)alternate == 0) character = &g_player_character_records[index].record;
    else character = &g_scenario_character_records[index];

    value = 0;
    switch (stat) {
    case 0: value = character->strength; break;
    case 1: value = character->vitality; break;
    case 2: value = character->intelligence; break;
    case 3: value = character->mentality; break;
    case 4: value = character->agility; break;
    case 5: value = character->dexterity; break;
    }
    return value;
}
