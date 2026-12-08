#include "common/types.h"
#include "game/battle_roster_types.h"

extern u8 D_8016D350(int primary_class_id, int secondary_class_id);
extern s8 equipment_get_intelligence_bonus(u16 item_id);
extern s8 equipment_get_mentality_bonus(u16 item_id);
extern float battle_compute_magic_attack_modifier(BattleRosterRecord *actor, BattleRosterRecord *target);

static inline s8 item_bonus(u16 item_id, s8 (*get_bonus)(u16))
{
    return item_id != 0 ? get_bonus(item_id) : 0;
}

static inline s16 sum_equipment_bonus(BattleRosterRecord *actor, s8 (*get_bonus)(u16))
{
    s16 sum;

    if (actor == (void *)0) {
        return 0;
    }
    sum = item_bonus(actor->equipment_slot_0, get_bonus);
    if (actor->equipment_slot_1 != 0) {
        sum += get_bonus(actor->equipment_slot_1);
    }
    if (actor->equipment_slot_2 != 0) {
        sum += get_bonus(actor->equipment_slot_2);
    }
    return actor->equipment_slot_3 != 0 ? sum + get_bonus(actor->equipment_slot_3) : sum;
}

int battle_compute_magic_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 base = D_8016D350((u8)actor->primary_class_id.word, (u8)actor->secondary_class_id.word);
    float power;

    power = (float)(base + sum_equipment_bonus(actor, equipment_get_intelligence_bonus)) / 6.0f;
    power *= (float)(actor->intelligence + 50) / 50.0f;
    power *= (float)(actor->mentality + sum_equipment_bonus(actor, equipment_get_mentality_bonus) + 100) / 100.0f;
    power *= (battle_compute_magic_attack_modifier(actor, target) + 100.0f) / 100.0f;
    return power;
}
