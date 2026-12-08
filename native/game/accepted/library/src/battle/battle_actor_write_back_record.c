#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"

typedef struct BattleActorStatSnapshot {
    u32 words[10];
} BattleActorStatSnapshot;

extern void func_0021D7CC(void *record);

/* Write the battle-adjusted stats of one actor to its selected roster. */
void battle_actor_write_back_record(void *record)
{
    BattleRosterRecord *actor = record;
    BattleActorStatSnapshot saved_stats;
    CharacterRecord *character;
    BattleSoldierPool *soldier_pool;
    int squad_source_index;
    u8 member_index;

    /* Preserve the 40-byte block beginning at HP across the battle update. */
    saved_stats = *(BattleActorStatSnapshot *)&actor->hp;
    actor->battle_flags &= ~0x1C;
    actor->unknown44 = 0;
    func_0021D7CC(actor);
    if (battle_actor_has_flag_12(actor) != 0) {
        return;
    }

    if (battle_actor_is_side_zero(actor) != 0) {
        squad_source_index = g_battle_side0_source.squad_index;
    } else {
        squad_source_index = g_battle_side1_source.squad_index;
    }
    if (squad_source_index < 30) {
        soldier_pool = &g_player_soldier_pool;
        character = &g_player_character_records[actor->member_index].record;
    } else {
        soldier_pool = &g_scenario_soldier_pool;
        character = &g_scenario_character_records[actor->member_index];
    }

    member_index = actor->member_index;
    if ((unsigned int)member_index < 100) {
        character->hp = actor->hp;
        character->alignment = actor->alignment;
        if (squad_source_index < 30) {
            character->max_hp = actor->max_hp;
            character->strength = actor->strength;
            character->vitality = actor->vitality;
            character->intelligence = actor->intelligence;
            character->mentality = actor->mentality;
            character->agility = actor->agility;
            character->dexterity = actor->dexterity;
            character->luck = actor->luck;
            ((CharacterRecord56 *)character)->experience = actor->experience;
            character->level = actor->level;
        }

        if (battle_actor_has_flag_1(actor) != 0) {
            character->status_flags |= 4;
        } else {
            character->status_flags &= 0xFB;
        }
    } else {
        soldier_pool->hp[member_index - 100] = actor->hp;
        if (battle_actor_is_absent_or_has_flag_0(actor) == 0 &&
            battle_actor_has_flag_1(actor) != 0) {
            soldier_pool->status_flags[actor->member_index - 100] |= 4;
        } else {
            soldier_pool->status_flags[actor->member_index - 100] &= 0xFB;
        }
    }

    *(BattleActorStatSnapshot *)&actor->hp = saved_stats;
}
