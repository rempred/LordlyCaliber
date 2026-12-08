#include "common/types.h"
#include "game/battle_roster_types.h"

extern u8 D_8016D3F8(int primary_class_id, int secondary_class_id);
extern s8 equipment_get_intelligence_bonus(u16 item_id);
extern s8 equipment_get_mentality_bonus(u16 item_id);
extern float battle_compute_target_defense_modifier(BattleRosterRecord *actor, BattleRosterRecord *target);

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

int battle_compute_magic_defense_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    float defense = D_8016D3F8((u8)target->primary_class_id.word, (u8)target->secondary_class_id.word) / 20.0f;

    defense *= (float)(target->mentality + sum_equipment_bonus(target, equipment_get_mentality_bonus) + 25) / 25.0f;
    defense *= (float)(target->intelligence + sum_equipment_bonus(target, equipment_get_intelligence_bonus) + 100) / 100.0f;
    defense *= (battle_compute_target_defense_modifier(actor, target) + 100.0f) / 100.0f;
    return defense;
}
