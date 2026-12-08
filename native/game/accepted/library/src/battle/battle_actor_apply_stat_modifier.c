#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"

enum {
    PLAYER_SQUAD_LIMIT = 30,
    CHARACTER_TABLE_CAPACITY = 100,
    STAT_MAX = 999,
    LUCK_MAX = 100
};

/* The leading double in the shared pool is 0.1. */
extern const double float_00229ef8;

static inline float *actor_stat_modifier_slot(BattleRosterRecord *actor)
{
    return (float *)&actor->unknown44;
}

static inline s16 clamp_stat(s16 value, s16 minimum, s16 maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value <= maximum) {
        return value;
    }
    return maximum;
}

static inline s16 adjusted_stat(s32 base, float adjustment, s16 maximum)
{
    s16 scaled = (s16)(s32)(base + base * adjustment);

    return clamp_stat(scaled, 0, maximum);
}

void battle_actor_apply_stat_modifier(BattleRosterRecord *actor, float adjustment)
{
    CharacterRecord *character;
    s32 source_index;

    if (battle_actor_is_side_zero(actor)) {
        source_index = g_battle_side0_source.squad_index;
    } else {
        source_index = g_battle_side1_source.squad_index;
    }

    if (source_index < PLAYER_SQUAD_LIMIT) {
        if ((u32)actor->member_index < CHARACTER_TABLE_CAPACITY) {
            character = &g_player_character_records[actor->member_index].record;
        } else {
            character = &g_player_character_records[0].record;
        }
    } else {
        if ((u32)actor->member_index < CHARACTER_TABLE_CAPACITY) {
            character = &g_scenario_character_records[actor->member_index];
        } else {
            character = &g_scenario_character_records[0];
        }
    }

    *actor_stat_modifier_slot(actor) += adjustment;
    adjustment = *actor_stat_modifier_slot(actor);
    if (battle_actor_has_flag_4(actor)) {
        adjustment -= float_00229ef8;
    }

    actor->strength = adjusted_stat((s16)character->strength, adjustment, STAT_MAX);
    actor->vitality = adjusted_stat((s16)character->vitality, adjustment, STAT_MAX);
    actor->intelligence = adjusted_stat((s16)character->intelligence, adjustment, STAT_MAX);
    actor->mentality = adjusted_stat((s16)character->mentality, adjustment, STAT_MAX);
    actor->agility = adjusted_stat((s16)character->agility, adjustment, STAT_MAX);
    actor->dexterity = adjusted_stat((s16)character->dexterity, adjustment, STAT_MAX);
    actor->luck = adjusted_stat(character->luck, adjustment, LUCK_MAX);
}
