#include "game/battle_roster_types.h"

extern signed char equipment_get_dexterity_bonus(unsigned short);
extern signed char equipment_get_agility_bonus(unsigned short);
extern int battle_compute_leader_class_bonus(BattleRosterRecord *);

static inline signed char item_bonus(unsigned short item, signed char (*lookup)(unsigned short))
{
    return item ? lookup(item) : 0;
}

static inline short equipment_bonus(BattleRosterRecord *actor, signed char (*lookup)(unsigned short))
{
    short first_pair, sum;
    if (!actor)
        return 0;
    first_pair = item_bonus(actor->equipment_slot_0, lookup);
    if (actor->equipment_slot_1)
        first_pair += lookup(actor->equipment_slot_1);
    sum = first_pair;
    if (actor->equipment_slot_2)
        sum += lookup(actor->equipment_slot_2);
    return actor->equipment_slot_3 ? sum + lookup(actor->equipment_slot_3) : sum;
}

int func_002361EC(BattleRosterRecord *actor)
{
    float power = actor->dexterity + equipment_bonus(actor, equipment_get_dexterity_bonus) + 50;
    float adjustment;
    int penalty;

    power *= (float)(actor->agility + equipment_bonus(actor, equipment_get_agility_bonus) + 100) / 55.0f;
    adjustment = battle_compute_leader_class_bonus(actor);
    if (!actor || actor->fatigue < 70)
        penalty = 0;
    else if (actor->fatigue < 80)
        penalty = 5;
    else if (actor->fatigue < 90)
        penalty = 18;
    else
        penalty = 40;
    adjustment -= penalty;
    power *= (adjustment + 100.0f) / 100.0f;
    return power;
}
