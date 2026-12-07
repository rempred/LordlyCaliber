#include "game/battle_roster_record.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"

extern u8 D_801976DC;
extern u8 D_801976E8;

void func_0021C074(void *record)
{
    BattleRosterRecord *actor = record;
    CharacterRecord56 *source;
    int source_index;

    if (battle_actor_is_side_zero(actor)) {
        source_index = D_801976DC;
    } else {
        source_index = D_801976E8;
    }
    if (source_index < 30) {
        source = &D_80193BC0[actor->member_index];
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
