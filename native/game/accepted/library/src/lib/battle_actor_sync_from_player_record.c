#include "game/battle_clash.h"
#include "game/battle_roster_record.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"


void battle_actor_sync_from_player_record(void *record)
{
    BattleRosterRecord *actor = record;
    CharacterRecord56 *source;
    int source_index;

    if (battle_actor_is_side_zero(actor)) {
        source_index = g_battle_side0_source.squad_index;
    } else {
        source_index = g_battle_side1_source.squad_index;
    }
    if (source_index < 30) {
        source = &g_player_character_records[actor->member_index];
        actor->hp = source->record.hp;
        actor->alignment = source->record.alignment;
        actor->strength = source->record.strength;
        actor->vitality = source->record.vitality;
        actor->intelligence = source->record.intelligence;
        actor->mentality = source->record.mentality;
        actor->agility = source->record.agility;
        actor->dexterity = source->record.dexterity;
        actor->luck = source->record.luck;
        actor->experience = source->experience;
        actor->max_hp = source->record.max_hp;
        actor->level = source->record.level;
    }
}
