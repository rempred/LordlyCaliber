#include "common/types.h"
#include "game/battle_roster_types.h"

extern u16 D_801C8FB8(void *actor);
extern u8 D_8016D2FC(int primary_class_id, int secondary_class_id);
extern s8 equipment_get_strength_bonus(u16 item_id);
extern s8 equipment_get_dexterity_bonus(u16 item_id);
extern int equipment_is_weapon(int item_id);
extern float battle_compute_physical_attack_modifier(BattleRosterRecord *actor, BattleRosterRecord *target);

static inline s8 dexterity_item_bonus(u16 item_id)
{
    return item_id != 0 ? equipment_get_dexterity_bonus(item_id) : 0;
}

static inline s16 sum_equipment_dexterity_bonus(BattleRosterRecord *actor)
{
    s16 sum;

    if (actor == (void *)0) {
        return 0;
    }
    sum = dexterity_item_bonus(actor->equipment_slot_0);
    if (actor->equipment_slot_1 != 0) {
        sum += equipment_get_dexterity_bonus(actor->equipment_slot_1);
    }
    if (actor->equipment_slot_2 != 0) {
        sum += equipment_get_dexterity_bonus(actor->equipment_slot_2);
    }
    return actor->equipment_slot_3 != 0 ? sum + equipment_get_dexterity_bonus(actor->equipment_slot_3) : sum;
}

static inline s16 weapon_strength_bonus(BattleRosterRecord *actor)
{
    u16 item_id;

    if (actor == (void *)0) {
        return 0;
    }
    item_id = D_801C8FB8(actor);
    return item_id != 0 ? equipment_get_strength_bonus(item_id) : 0;
}

static inline s16 sum_non_weapon_strength_bonus(BattleRosterRecord *actor)
{
    s16 sum;

    if (!equipment_is_weapon(actor->equipment_slot_0)) {
        sum = equipment_get_strength_bonus(actor->equipment_slot_0);
    } else {
        sum = 0;
    }
    if (!equipment_is_weapon(actor->equipment_slot_1)) {
        sum += equipment_get_strength_bonus(actor->equipment_slot_1);
    }
    if (!equipment_is_weapon(actor->equipment_slot_2)) {
        sum += equipment_get_strength_bonus(actor->equipment_slot_2);
    }
    return !equipment_is_weapon(actor->equipment_slot_3)
        ? sum + equipment_get_strength_bonus(actor->equipment_slot_3)
        : sum;
}

int battle_compute_physical_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 base = D_8016D2FC((u8)actor->primary_class_id.word, (u8)actor->secondary_class_id.word);
    float power;

    power = (float)(base + weapon_strength_bonus(actor)) / 6.0f;
    power *= (float)(actor->strength + sum_non_weapon_strength_bonus(actor) + 50) / 50.0f;
    power *= (float)(actor->dexterity + sum_equipment_dexterity_bonus(actor) + 100) / 100.0f;
    power *= (battle_compute_physical_attack_modifier(actor, target) + 100.0f) / 100.0f;
    return power;
}
