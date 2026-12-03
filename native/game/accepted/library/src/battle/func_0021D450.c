#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"

extern u8 D_801976DC;
extern u8 D_801976E8;
/* The leading double in the shared pool is 0.1. */
extern const double float_00229ef8;

typedef union BattleStatRecord {
    BattleRosterRecord actor;
    struct {
        u8 prefix[0x44];
        float adjustment;
    } stats;
} BattleStatRecord;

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

void func_0021D450(BattleRosterRecord *actor, float adjustment)
{
    CharacterRecord *character;
    s32 source_index;

    if (battle_actor_is_side_zero(actor)) {
        source_index = D_801976DC;
    } else {
        source_index = D_801976E8;
    }

    if (source_index < 30) {
        if ((u32)actor->member_index < 100) {
            character = &D_80193BC0[actor->member_index].record;
        } else {
            character = &D_80193BC0[0].record;
        }
    } else {
        if ((u32)actor->member_index < 100) {
            character = &D_80195560[actor->member_index];
        } else {
            character = D_80195560;
        }
    }

    ((BattleStatRecord *)actor)->stats.adjustment += adjustment;
    adjustment = ((BattleStatRecord *)actor)->stats.adjustment;
    if (battle_actor_has_flag_4(actor)) {
        adjustment -= float_00229ef8;
    }

    actor->strength = adjusted_stat((s16)character->strength, adjustment, 999);
    actor->vitality = adjusted_stat((s16)character->vitality, adjustment, 999);
    actor->intelligence = adjusted_stat((s16)character->intelligence, adjustment, 999);
    actor->mentality = adjusted_stat((s16)character->mentality, adjustment, 999);
    actor->agility = adjusted_stat((s16)character->agility, adjustment, 999);
    actor->dexterity = adjusted_stat((s16)character->dexterity, adjustment, 999);
    actor->luck = adjusted_stat(character->luck, adjustment, 100);
}
