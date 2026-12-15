/*
 * Battle power, accuracy, evasion and hit chance.
 *
 * BattleRosterRecord supplies the class pair, stats, four equipment IDs, formation
 * and fatigue. Attack and defense scores feed battle_compute_attack_amount. Target
 * selection also compares attack powers. The hit calculation accepts scores supplied
 * by the caller and leaves the random roll to that caller.
 *
 * For balance changes, the five power functions divide attack bases by 6 and defense
 * bases by 20. Tune battle_compute_accuracy_power and battle_compute_evasion_power
 * separately at divisors 55 and 50. The side zero bonus of 10 and the final limits
 * live in battle_compute_hit_chance. Fatigue thresholds recur here and in the roster
 * modifiers. Editing one copy affects only that path.
 */

#include "game/battle_roster_side_one.h"
#include "game/battle_record_flag.h"
#include "common/types.h"
#include "game/battle_roster_record.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

typedef float f32;

/*
 * The signed tables contribute percentage points. D_801976D9 is the terrain byte of
 * the clash descriptor.
 */
extern s8 D_801F6A44[][7];
extern u8 D_801976D9;
extern s8 g_battle_terrain_movement_modifiers[7][27];
extern s8 g_battle_element_affinity_table[][5];
extern s8 g_battle_attack_row_modifiers[][3];

u8 battle_formation_row_to_rank(int formation_row);
int battle_actor_secondary_class_is_56_to_68_or_164(BattleUnit *target);
int equipment_get_inflict_flags(int equipment_id);
int battle_compute_leader_class_bonus(BattleRosterRecord *actor);
u16 battle_actor_find_weapon(void *actor);
/*
 * Class coefficients use field_3D[0] for physical attack, [1] for magic attack, [2]
 * for physical defense and [3] for magic defense. The getters select the primary row
 * when its related class matches the secondary ID, otherwise the secondary row.
 */
u8 class_get_physical_attack_coefficient(int primary_class_id, int secondary_class_id);
int equipment_is_weapon(int item_id);
float battle_compute_physical_attack_modifier(BattleRosterRecord *actor, BattleRosterRecord *target);
u8 class_get_physical_defense_coefficient(int primary_class_id, int secondary_class_id);
float battle_compute_target_defense_modifier(BattleRosterRecord *actor, BattleRosterRecord *target);
u8 class_get_magic_attack_coefficient(int primary_class_id, int secondary_class_id);
u8 class_get_magic_defense_coefficient(int primary_class_id, int secondary_class_id);
int event_flag_test(signed short);

/* === Magic attack modifiers === */

/*
 * Return the actor's adjustment for the effective attack element. Keep IDs 1 through
 * 6, fold 9 and 13 to 1, 10 and 14 to 2, 11 to 3 and 12 to 4. Other IDs use row zero.
 */
static inline float battle_element_adjustment(u32 element, BattleRosterRecord *actor)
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

    /*
     * Elements 5 and 6 gain one point per ten alignment points in opposite
     * directions. All other rows use the actor's own element as the column.
     */
    if (element == 5) {
        return (actor->alignment - 50) * 0.1;
    }
    if (element == 6) {
        return (50 - actor->alignment) * 0.1;
    }
    return g_battle_element_affinity_table[element][actor->element];
}

/*
 * Return 5 only against a target of secondary class 56 through 68 or 164 when the
 * attacker has secondary class 20 or inflict bit 0x01 on any item. The bonus applies
 * once regardless of how many slots qualify.
 */
static inline int battle_equipment_adjustment(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    int result = 0;

    if (battle_actor_secondary_class_is_56_to_68_or_164((BattleUnit *)target)) {
        if (actor->secondary_class_id.word == 20) {
            result = 5;
        } else {
            /*
             * The four lookups include zero IDs. OR tests the union of the inflict
             * bytes.
             */
            u8 slot0_flags = equipment_get_inflict_flags(actor->equipment_slot_0);
            u8 slot1_flags = equipment_get_inflict_flags(actor->equipment_slot_1);
            u8 slot2_flags = equipment_get_inflict_flags(actor->equipment_slot_2);
            u8 slot3_flags = equipment_get_inflict_flags(actor->equipment_slot_3);

            if ((slot0_flags | slot1_flags | slot2_flags | slot3_flags) & 1) {
                result = 5;
            }
        }
    }
    return result;
}

/*
 * Return the signed D_801F6A44 entry for the actor's weapon element and the folded
 * attack element. The weapon still selects the row when a spellbook determined the
 * attack element.
 */
static inline int battle_equipment_element_adjustment(BattleRosterRecord *actor)
{
    u8 element = attack_get_effective_element((u8)actor->action_id, actor->equipment_slot_0,
                                              actor->equipment_slot_1, actor->equipment_slot_2,
                                              actor->equipment_slot_3);
    u8 equipment_element = equipment_get_element(battle_actor_find_weapon(actor));

    /* Only the attack element is reduced to the seven column indices 0 through 6. */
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

    return D_801F6A44[equipment_element][element];
}

/*
 * Sum terrain, actor affinity, weapon affinity, attack row, conditional equipment and
 * leader points, then subtract fatigue. The target only gates the equipment bonus.
 * The result can be fractional and has no local clamp.
 */
static float battle_compute_magic_attack_modifier(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 element = attack_get_effective_element((u8)actor->action_id, actor->equipment_slot_0,
                                              actor->equipment_slot_1, actor->equipment_slot_2,
                                              actor->equipment_slot_3);
    u32 movement_index = class_get_movement_type(actor->primary_class_id.bytes.low,
                                                 actor->secondary_class_id.bytes.low);
    u32 mode = 15;
    float adjustment;
    u8 formation;
    int fatigue_penalty;

    /*
     * Subtract one as unsigned before taking the movement row modulo 7. Terrain bit
     * 0x80 forces column 15. Otherwise the terrain byte wraps modulo 27.
     */
    movement_index = (movement_index - 1) % 7;
    if (!(D_801976D9 & 0x80)) {
        mode = D_801976D9;
    }
    mode %= 27;

    adjustment = g_battle_terrain_movement_modifiers[movement_index][mode];
    adjustment += battle_element_adjustment(element, actor);
    adjustment += battle_equipment_element_adjustment(actor);
    /* The formation row maps to a rank within the attack category's three columns. */
    formation = battle_formation_row_to_rank(actor->formation_row);
    adjustment += g_battle_attack_row_modifiers[(u8)attack_get_category((u8)actor->action_id)][formation];
    adjustment += battle_equipment_adjustment(actor, target);
    adjustment += battle_compute_leader_class_bonus(actor);

    /* Fatigue costs 0 below 70, 5 at 70 to 79, 18 at 80 to 89 and 40 from 90. */
    if (actor == 0 || actor->fatigue < 70) {
        fatigue_penalty = 0;
    } else if (actor->fatigue < 80) {
        fatigue_penalty = 5;
    } else if (actor->fatigue < 90) {
        fatigue_penalty = 18;
    } else {
        fatigue_penalty = 40;
    }
    return adjustment - fatigue_penalty;
}

/* === Leader and evasion adjustments === */

/*
 * Return the actor's leader class bonus less the fatigue penalty. The leader lookup
 * runs first. A null actor skips only the local penalty calculation.
 */
f32 battle_compute_leader_bonus_after_fatigue(BattleRosterRecord *actor)
{
    f32 base = battle_compute_leader_class_bonus(actor);
    s32 penalty = 0;
    if (actor != 0) {
        if (actor->fatigue >= 70) {
            if (actor->fatigue < 80) {
                penalty = 5;
            } else if (actor->fatigue < 90) {
                penalty = 18;
            } else {
                penalty = 40;
            }
        }
    }
    return base - penalty;
}

/*
 * Return the actor's evasion modifier in points. It combines movement on this terrain
 * with the leader bonus and the same 70, 80 and 90 fatigue steps. It has no attack
 * row or affinity term.
 */
static f32 battle_compute_evasion_modifier(BattleRosterRecord *actor)
{
    u32 movement = class_get_movement_type((u8)actor->primary_class_id.word,
                               (u8)actor->secondary_class_id.word);
    u32 terrain;
    f32 modifier;
    s32 penalty;
    /*
     * The unsigned movement index wraps modulo 7 after subtracting one, even for
     * zero.
     */
    movement = (movement - 1) % 7;
    terrain = 15;
    if (!(D_801976D9 & 0x80)) {
        terrain = D_801976D9;
    }
    terrain %= 27;
    modifier = g_battle_terrain_movement_modifiers[movement][terrain];
    modifier += battle_compute_leader_class_bonus(actor);
    if (actor == 0 || actor->fatigue < 70) {
        penalty = 0;
    } else if (actor->fatigue < 80) {
        penalty = 5;
    } else if (actor->fatigue < 90) {
        penalty = 18;
    } else {
        penalty = 40;
    }
    return modifier - penalty;
}

/* === Equipment contributions === */

/* Return the signed bonus selected by get_bonus, treating item ID zero as empty. */
static inline s8 item_bonus(u16 item_id, s8 (*get_bonus)(u16))
{
    return item_id != 0 ? get_bonus(item_id) : 0;
}

/*
 * Sum get_bonus over the actor's four nonzero equipment IDs. A null actor gives zero.
 * Each item contributes a signed byte to the wider sum. For item 132 the six main
 * stat getters divide their respective external values by 20.
 */
static inline s16 sum_equipment_bonus(BattleRosterRecord *actor, s8 (*get_bonus)(u16))
{
    s16 sum;

    if (actor == 0) {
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

/*
 * Return STR from the actor's selected weapon, or zero for a missing actor or weapon.
 * Only this weapon contributes to the physical attack base.
 */
static inline s16 weapon_strength_bonus(BattleRosterRecord *actor)
{
    u16 item_id;

    if (actor == 0) {
        return 0;
    }
    item_id = battle_actor_find_weapon(actor);
    return item_id != 0 ? equipment_get_strength_bonus(item_id) : 0;
}

/*
 * Return STR from every slot that fails equipment_is_weapon. This excludes additional
 * weapons too. There is no separate empty slot check in this sum.
 */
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

/* === Attack and defense power === */

/*
 * In these formulas an equipped stat means the roster value plus bonuses from all
 * occupied slots. Multiply float factors in order and truncate on return. The last
 * factor is (100 + modifier) / 100. These calculations leave stats unchanged and do
 * not cap the result.
 */
/*
 * Return physical power against target. Start with (class coefficient + weapon STR) /
 * 6. Scale by (50 + raw STR + nonweapon STR) / 50, then (100 + equipped DEX) / 100
 * and the physical modifier.
 */
int battle_compute_physical_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 base = class_get_physical_attack_coefficient((u8)actor->primary_class_id.word, (u8)actor->secondary_class_id.word);
    float power;

    power = (float)(base + weapon_strength_bonus(actor)) / 6.0f;
    /* Only nonweapon equipment joins the roster STR in this factor. */
    power *= (float)(actor->strength + sum_non_weapon_strength_bonus(actor) + 50) / 50.0f;
    power *= (float)(actor->dexterity + sum_equipment_bonus(actor, equipment_get_dexterity_bonus) + 100) / 100.0f;
    power *= (battle_compute_physical_attack_modifier(actor, target) + 100.0f) / 100.0f;
    return power;
}

/*
 * Return the target's physical defense against actor. Start with the class
 * coefficient divided by 20. Multiply by (25 + equipped VIT) / 25, (100 + equipped
 * STR) / 100 and the defense modifier. Here the STR sum includes weapons.
 */
int battle_compute_physical_defense_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    float defense = class_get_physical_defense_coefficient((u8)target->primary_class_id.word, (u8)target->secondary_class_id.word) / 20.0f;

    defense *= (float)(target->vitality + sum_equipment_bonus(target, equipment_get_vitality_bonus) + 25) / 25.0f;
    defense *= (float)(target->strength + sum_equipment_bonus(target, equipment_get_strength_bonus) + 100) / 100.0f;
    defense *= (battle_compute_target_defense_modifier(actor, target) + 100.0f) / 100.0f;
    return defense;
}

/*
 * Return DEX power against target. Use the physical coefficient plus gear DEX divided
 * together by 6. Multiply by (50 + raw DEX) / 50 and (100 + equipped VIT) / 100. The
 * same physical modifier applies to both attack formulas.
 */
int battle_compute_dexterity_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 base = class_get_physical_attack_coefficient((u8)actor->primary_class_id.word, (u8)actor->secondary_class_id.word);
    float power;

    power = (float)(base + sum_equipment_bonus(actor, equipment_get_dexterity_bonus)) / 6.0f;
    /* Gear DEX already entered the base. This factor uses the roster stat alone. */
    power *= (float)(actor->dexterity + 50) / 50.0f;
    power *= (float)(actor->vitality + sum_equipment_bonus(actor, equipment_get_vitality_bonus) + 100) / 100.0f;
    power *= (battle_compute_physical_attack_modifier(actor, target) + 100.0f) / 100.0f;
    return power;
}

/*
 * Return magic power against target. Use (magic coefficient + gear INT) / 6, then (50
 * + raw INT) / 50, (100 + equipped MEN) / 100 and the magic attack modifier.
 */
int battle_compute_magic_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 base = class_get_magic_attack_coefficient((u8)actor->primary_class_id.word, (u8)actor->secondary_class_id.word);
    float power;

    power = (float)(base + sum_equipment_bonus(actor, equipment_get_intelligence_bonus)) / 6.0f;
    power *= (float)(actor->intelligence + 50) / 50.0f;
    power *= (float)(actor->mentality + sum_equipment_bonus(actor, equipment_get_mentality_bonus) + 100) / 100.0f;
    power *= (battle_compute_magic_attack_modifier(actor, target) + 100.0f) / 100.0f;
    return power;
}

/*
 * Return the target's magic defense against actor. Start with the magic defense
 * coefficient divided by 20. Multiply by (25 + equipped MEN) / 25, (100 + equipped
 * INT) / 100 and the same defense factor as physical defense.
 */
int battle_compute_magic_defense_power(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    float defense = class_get_magic_defense_coefficient((u8)target->primary_class_id.word, (u8)target->secondary_class_id.word) / 20.0f;

    defense *= (float)(target->mentality + sum_equipment_bonus(target, equipment_get_mentality_bonus) + 25) / 25.0f;
    defense *= (float)(target->intelligence + sum_equipment_bonus(target, equipment_get_intelligence_bonus) + 100) / 100.0f;
    defense *= (battle_compute_target_defense_modifier(actor, target) + 100.0f) / 100.0f;
    return defense;
}

/* === Accuracy and evasion === */

/*
 * Sum signed lookup results for the actor's nonempty slots, or return zero for a null
 * actor. The separate first pair keeps KMC register allocation stable in
 * battle_compute_accuracy_power.
 */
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

/*
 * Return the truncated accuracy numerator. Multiply (equipped DEX + 50) by (equipped
 * AGI + 100) / 55 and by (100 + leader bonus - fatigue penalty) / 100. This path has
 * its own fatigue thresholds and omits terrain.
 */
int battle_compute_accuracy_power(BattleRosterRecord *actor)
{
    float power = actor->dexterity + equipment_bonus(actor, equipment_get_dexterity_bonus) + 50;
    float adjustment;
    int penalty;

    power *= (float)(actor->agility + equipment_bonus(actor, equipment_get_agility_bonus) + 100) / 55.0f;
    adjustment = battle_compute_leader_class_bonus(actor);
    /* Apply a penalty of 5, 18 or 40 points at fatigue 70, 80 or 90 respectively. */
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

/*
 * Return the truncated evasion denominator. Start with equipped AGI + 50 and scale by
 * (equipped DEX + 100) / 50 and (100 + evasion modifier) / 100. Terrain contributes
 * through the modifier.
 */
s32 battle_compute_evasion_power(BattleRosterRecord *actor)
{
    f32 power = actor->agility + sum_equipment_bonus(actor, equipment_get_agility_bonus) + 50;
    power *= (f32)(actor->dexterity + sum_equipment_bonus(actor, equipment_get_dexterity_bonus) + 100) / 50.0f;
    power *= (battle_compute_evasion_modifier(actor) + 100.0f) / 100.0f;
    return power;
}

/* === Luck and hit chance === */

/* Return this item's signed luck bonus, or zero for an empty slot. */
static inline s8 luck_item_bonus(u16 item_id)
{
    return item_id ? equipment_get_luck_bonus(item_id) : 0;
}

/*
 * Sum luck from all nonempty slots, returning zero for a missing actor. The caller
 * adds the roster luck separately.
 */
static inline s16 sum_luck_bonus(BattleRosterRecord *actor)
{
    s16 sum;

    if (!actor) {
        return 0;
    }
    sum = luck_item_bonus(actor->equipment_slot_0);
    if (actor->equipment_slot_1) {
        sum += equipment_get_luck_bonus(actor->equipment_slot_1);
    }
    if (actor->equipment_slot_2) {
        sum += equipment_get_luck_bonus(actor->equipment_slot_2);
    }
    return actor->equipment_slot_3 ? sum + equipment_get_luck_bonus(actor->equipment_slot_3) : sum;
}

/*
 * Return a percentage from 0 through 100 for actor against target. Callers can
 * replace the accuracy numerator with a packet value. The ratio uses floating point
 * and assumes a nonzero denominator. No roll is made here.
 */
s32 battle_compute_hit_chance(BattleRosterRecord *actor, BattleRosterRecord *target, s32 numerator, s32 denominator)
{
    s32 chance;
    s32 actor_luck;
    /*
     * Target flag bits 1, 2 or 3 (mask 0x0E) and secondary class 1 each force 100
     * before any event override.
     */
    if (battle_actor_has_flag_1(target) != 0 || battle_actor_has_flag_2(target) != 0 || battle_actor_has_flag_3(target) != 0) {
        return 100;
    }
    if (battle_actor_secondary_class_is_one(target) != 0) {
        return 100;
    }
    /*
     * Truncate (numerator / denominator) times (100 + equipped luck difference)
     * before adding 10 for side zero and clamping.
     */
    actor_luck = actor->luck + sum_luck_bonus(actor);
    chance = (f32)numerator / (f32)denominator * (f32)(actor_luck - (target->luck + sum_luck_bonus(target)) + 100);
    if (battle_actor_is_side_zero(actor) != 0) {
        chance += 10;
    }
    if (chance < 0) {
        chance = 0;
    }
    if (chance > 100) {
        chance = 100;
    }
    /* Event flag 0xB2 forces 100 for side zero and 0 for side one on this path. */
    if (event_flag_test(0xB2) != 0 && battle_actor_is_side_zero(actor) != 0) {
        return 100;
    }
    if (event_flag_test(0xB2) != 0) {
        if (battle_actor_is_side_one(actor) != 0) {
            return 0;
        }
    }
    return chance;
}

/* === Pair comparison === */

/*
 * Compare two byte codes. Either 0, 7, 8 or 15 makes the score zero. Codes 5 and 6
 * score +1 for a matching pair, -1 for opposite members and zero against any other
 * code. Remaining pairs return 1 minus the absolute difference after folding.
 */
s32 func_0023683C(u8 first, u8 second)
{
    s32 difference;
    if (first == 0 || second == 0) {
        return 0;
    }
    if (first == 7 || second == 7) {
        return 0;
    }
    if (first == 8 || second == 8) {
        return 0;
    }
    if (first == 15 || second == 15) {
        return 0;
    }
    if ((u8)(first - 5) < 2) {
        if ((u8)(second - 5) < 2) {
            return (first != second) ? -1 : 1;
        }
        return 0;
    }
    if ((u8)(second - 5) < 2) {
        return 0;
    }
    /*
     * Fold each remaining code from 9 upward into 1 through 4. The largest distance
     * is 3, so the minimum score is -2.
     */
    if (first >= 9) {
        first = (first - 9) % 4 + 1;
    }
    if (second >= 9) {
        second = (second - 9) % 4 + 1;
    }
    difference = first - second;
    if (difference <= 0) {
        difference = second - first;
    }
    return 1 - difference;
}
