/*
 * Battle amounts for single attacks and actions with caller supplied power.
 *
 * BattleRosterRecord supplies the attacker's action, both luck totals and the
 * target's defenses. The effect byte in g_battle_action_table selects two stages of
 * the calculation. Element resistance uses class and equipment getters plus
 * g_battle_element_affinity_table or the target's alignment. These routines return an
 * amount. The caller decides how to apply it to HP.
 *
 * To tune effects, edit ADJUST_POWER for multipliers before defense and ADJUST_AMOUNT
 * for replacements after variation. In battle_compute_attack_amount, the argument 10
 * controls the variation range. Both 9999 limits matter when event flag 0xB2 is set.
 * Turn resolution can still double the returned amount on a critical hit.
 */

#include "common/types.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/equipment_data.h"

/* === Action data and combat inputs === */

typedef struct BattleActionEntry {
    u8 bytes[16];
} BattleActionEntry;

/* Offsets within a 16 byte battle action entry. The action ID indexes the table. */
enum { PRIMARY_EFFECT_OFFSET = 4, SECONDARY_EFFECT_OFFSET = 8 };

extern const BattleActionEntry g_battle_action_table[];
extern s8 g_battle_element_affinity_table[][5];

int battle_compute_physical_defense_power(BattleRosterRecord *actor, BattleRosterRecord *target);
int battle_compute_magic_defense_power(BattleRosterRecord *actor, BattleRosterRecord *target);
u8 class_get_physical_resistance(int primary_class_id, int secondary_class_id);
u8 class_get_air_resistance(int primary_class_id, int secondary_class_id);
u8 class_get_fire_resistance(int primary_class_id, int secondary_class_id);
u8 class_get_earth_resistance(int primary_class_id, int secondary_class_id);
u8 class_get_water_resistance(int primary_class_id, int secondary_class_id);
u8 class_get_virtue_resistance(int primary_class_id, int secondary_class_id);
u8 class_get_bane_resistance(int primary_class_id, int secondary_class_id);
int battle_roll_bounded_gaussian(int limit);
int event_flag_test(s16 flag_id);
int battle_compute_physical_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);
int battle_compute_dexterity_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);
int battle_compute_magic_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);

/* === Equipment and elemental resistance === */

/*
 * Generate a signed sum for each resistance and for luck. A null unit contributes
 * zero. The first slot helper and the three remaining tests skip empty item IDs.
 */
#define DEFINE_EQUIPMENT_SUM(sum_fn, first_fn, getter) \
    static inline s8 first_fn(u16 item_id) \
    { \
        return item_id != 0 ? getter(item_id) : 0; \
    } \
    static inline s16 sum_fn(BattleRosterRecord *unit) \
    { \
        s16 sum; \
        if (unit == 0) { \
            return 0; \
        } \
        sum = first_fn(unit->equipment_slot_0); \
        if (unit->equipment_slot_1 != 0) { \
            sum += getter(unit->equipment_slot_1); \
        } \
        if (unit->equipment_slot_2 != 0) { \
            sum += getter(unit->equipment_slot_2); \
        } \
        return unit->equipment_slot_3 != 0 ? sum + getter(unit->equipment_slot_3) : sum; \
    }

DEFINE_EQUIPMENT_SUM(equipment_sum_physical_resistance, equipment_first_physical_resistance,
                     equipment_get_physical_resistance_bonus)
DEFINE_EQUIPMENT_SUM(equipment_sum_air_resistance, equipment_first_air_resistance,
                     equipment_get_air_resistance_bonus)
DEFINE_EQUIPMENT_SUM(equipment_sum_fire_resistance, equipment_first_fire_resistance,
                     equipment_get_fire_resistance_bonus)
DEFINE_EQUIPMENT_SUM(equipment_sum_earth_resistance, equipment_first_earth_resistance,
                     equipment_get_earth_resistance_bonus)
DEFINE_EQUIPMENT_SUM(equipment_sum_water_resistance, equipment_first_water_resistance,
                     equipment_get_water_resistance_bonus)
DEFINE_EQUIPMENT_SUM(equipment_sum_virtue_resistance, equipment_first_virtue_resistance,
                     equipment_get_virtue_resistance_bonus)
DEFINE_EQUIPMENT_SUM(equipment_sum_bane_resistance, equipment_first_bane_resistance,
                     equipment_get_bane_resistance_bonus)
DEFINE_EQUIPMENT_SUM(equipment_sum_luck, equipment_first_luck,
                     equipment_get_luck_bonus)

#undef DEFINE_EQUIPMENT_SUM

/*
 * Return the target's affinity adjustment in resistance points. Fold alternate IDs
 * into rows 1 to 4. Elements 5 and 6 use opposite slopes around alignment 50. The
 * table column is the target's own element, with no remapping here.
 */
static inline float battle_element_adjustment(u32 element, BattleRosterRecord *target)
{
    switch (element) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        break;
    case 11:
        element = 3;
        break;
    case 12:
        element = 4;
        break;
    case 9:
    case 13:
        element = 1;
        break;
    case 10:
    case 14:
        element = 2;
        break;
    default:
        element = 0;
        break;
    }

    /* Ten alignment points change the adjustment by one point in either direction. */
    if (element == 5) {
        return (target->alignment - 50) * 0.1;
    }
    if (element == 6) {
        return (50 - target->alignment) * 0.1;
    }
    return g_battle_element_affinity_table[element][target->element];
}

/* === Action effect rules === */

#define LOWER_BOUND(value, minimum) ((value) > (minimum) ? (value) : (minimum))
#define UPPER_BOUND(value, maximum) ((value) < (maximum) ? (value) : (maximum))

/*
 * Effects 7 and 8 multiply incoming power by 1.5 and 1.6 before defense is
 * subtracted.
 */
#define ADJUST_POWER(power, effect) { \
    switch (effect) { \
    case 7: \
        power *= 1.5; \
        break; \
    case 8: \
        power *= 1.6; \
        break; \
    } \
}

/*
 * Only effects 2 and 10 scale the computed integer, by one half and 0.8 respectively.
 * Effects 3 and 9 use the actor's current HP divided by 20 or 2. Effect 4 takes half
 * the target's current HP, 5 takes one sixth of power and 6 uses fixed_amount. Each
 * assignment discards any fraction before the minimum is enforced.
 */
#define ADJUST_AMOUNT(amount, power, fixed_amount, actor, target, effect) { \
    switch (effect) { \
    case 5: \
        amount = power / 6.0f; \
        break; \
    case 2: \
        amount /= 2; \
        break; \
    case 3: \
        amount = (u16)((actor)->hp / 20); \
        break; \
    case 4: \
        amount = (target)->hp / 2; \
        break; \
    case 6: \
        amount = fixed_amount; \
        break; \
    case 9: \
        amount = (actor)->hp / 2; \
        break; \
    case 10: \
        amount *= 0.8; \
        break; \
    } \
}

/* === Amount calculation === */

/*
 * Resolve power from actor against target. A nonzero secondary selects byte +0x08 in
 * place of +0x04 for both effect stages. Only effect 6 reads fixed_amount. In flags,
 * bit 0x01 cancels resistance and bit 0x02 forces a factor of one after the random
 * draw. Neither bit cancels defense.
 *
 * After the power adjustment, truncate the following product before applying the
 * amount effect.
 *     (power - defense + luck_difference) * (100 - resistance) / 100 * variation
 *
 * Clamp the adjusted integer to 1 through 9999. Event flag 0xB2 then quadruples the
 * side zero result up to 9999 and returns zero for side one. Neither roster record is
 * written here.
 */
int battle_compute_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target, float power,
                                 int secondary, int fixed_amount, int flags)
{
    float defense;
    float resistance;
    float luck_difference;
    float variation;
    int actor_luck;
    int amount;
    u8 element;

    if (!secondary) {
        ADJUST_POWER(power, g_battle_action_table[actor->action_id].bytes[PRIMARY_EFFECT_OFFSET]);
    } else {
        ADJUST_POWER(power, g_battle_action_table[actor->action_id].bytes[SECONDARY_EFFECT_OFFSET]);
    }

    /* Kinds 4 and 5 use DEX for offense but still face physical defense. */
    defense = actor->action_kind == 3
        ? battle_compute_magic_defense_power(actor, target)
        : battle_compute_physical_defense_power(actor, target);

    /*
     * Only the low byte selects the attack record. Elements 0xFF and 0x0F there defer
     * to a spellbook for category 3 or a weapon otherwise.
     */
    element = attack_get_effective_element((u8)actor->action_id, actor->equipment_slot_0,
                                           actor->equipment_slot_1, actor->equipment_slot_2,
                                           actor->equipment_slot_3);

    /*
     * Dispatch on the effective ID before folding aliases. ID 0 skips affinity. An
     * unlisted ID skips even the physical resistance sum.
     */
    switch (element) {
    case 0:
        resistance = class_get_physical_resistance(target->primary_class_id.bytes.low,
                                                   target->secondary_class_id.bytes.low);
        resistance += equipment_sum_physical_resistance(target);
        break;
    case 1:
    case 9:
    case 13:
        resistance = class_get_air_resistance(target->primary_class_id.bytes.low,
                                              target->secondary_class_id.bytes.low);
        resistance += equipment_sum_air_resistance(target);
        resistance += battle_element_adjustment(element, target);
        break;
    case 2:
    case 10:
    case 14:
        resistance = class_get_fire_resistance(target->primary_class_id.bytes.low,
                                               target->secondary_class_id.bytes.low);
        resistance += equipment_sum_fire_resistance(target);
        resistance += battle_element_adjustment(element, target);
        break;
    case 3:
    case 11:
        resistance = class_get_earth_resistance(target->primary_class_id.bytes.low,
                                                target->secondary_class_id.bytes.low);
        resistance += equipment_sum_earth_resistance(target);
        resistance += battle_element_adjustment(element, target);
        break;
    case 4:
    case 12:
        resistance = class_get_water_resistance(target->primary_class_id.bytes.low,
                                                target->secondary_class_id.bytes.low);
        resistance += equipment_sum_water_resistance(target);
        resistance += battle_element_adjustment(element, target);
        break;
    case 5:
        resistance = class_get_virtue_resistance(target->primary_class_id.bytes.low,
                                                 target->secondary_class_id.bytes.low);
        resistance += equipment_sum_virtue_resistance(target);
        resistance += battle_element_adjustment(5, target);
        break;
    case 6:
        resistance = class_get_bane_resistance(target->primary_class_id.bytes.low,
                                               target->secondary_class_id.bytes.low);
        resistance += equipment_sum_bane_resistance(target);
        resistance += battle_element_adjustment(6, target);
        break;
    default:
        resistance = 0.0f;
        break;
    }

    /*
     * Clamp the entire sum. A negative equipment bonus can offset class resistance
     * down to zero.
     */
    resistance = UPPER_BOUND(LOWER_BOUND(resistance, 0.0f), 100.0f);
    if (flags & 1) {
        resistance = 0.0f;
    }

    /*
     * Equipment luck affects both sides. Each point of difference adds one before
     * scaling.
     */
    actor_luck = actor->luck + equipment_sum_luck(actor);
    luck_difference = actor_luck - (target->luck + equipment_sum_luck(target));
    /*
     * D_801CD108 draws a bounded Gaussian sample from -10 through 10 here, giving
     * factors 0.90 through 1.10. Bit 0x02 still consumes the sample.
     */
    variation = (battle_roll_bounded_gaussian(10) + 100) / 100.0;
    if (flags & 2) {
        variation = 1.0f;
    }

    /*
     * At 100 resistance the product is zero. HP, power and fixed amount effects can
     * still replace it.
     */
    amount = (power - defense + luck_difference) * (100.0f - resistance) / 100.0f * variation;

    if (!secondary) {
        ADJUST_AMOUNT(amount, power, fixed_amount, actor, target,
                      g_battle_action_table[actor->action_id].bytes[PRIMARY_EFFECT_OFFSET]);
    } else {
        ADJUST_AMOUNT(amount, power, fixed_amount, actor, target,
                      g_battle_action_table[actor->action_id].bytes[SECONDARY_EFFECT_OFFSET]);
    }

    /* Even a zero or negative replacement gets the minimum before the event check. */
    if (amount < 1) {
        amount = 1;
    }
    if (amount > 9999) {
        amount = 9999;
    }
    if (event_flag_test(0xB2) && battle_actor_is_side_zero(actor)) {
        return UPPER_BOUND(LOWER_BOUND(amount * 4, 0), 9999);
    }
    if (event_flag_test(0xB2) && battle_actor_is_side_one(actor)) {
        return 0;
    }
    return amount;
}

#undef ADJUST_POWER
#undef ADJUST_AMOUNT

/*
 * Choose the actor's power against target by action kind. Kinds 4 and 5 use DEX, 3
 * uses magic and the rest use physical power. Forward secondary, fixed_amount and
 * flags unchanged and return the shared result, including its variation draw and
 * event override.
 */
int battle_resolve_single_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,
                                        int secondary, int fixed_amount, int flags)
{
    float power;

    /* The unsigned byte test accepts exactly 4 and 5. */
    if ((u8)(actor->action_kind - 4) < 2) {
        power = battle_compute_dexterity_attack_power(actor, target);
    } else if (actor->action_kind == 3) {
        power = battle_compute_magic_attack_power(actor, target);
    } else {
        power = battle_compute_physical_attack_power(actor, target);
    }
    return battle_compute_attack_amount(actor, target, power, secondary, fixed_amount, flags);
}
