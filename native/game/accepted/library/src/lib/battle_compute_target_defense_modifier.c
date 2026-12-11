#include "common/types.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_types.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

extern int D_801C8D84(BattleRosterRecord *actor);
extern u8 D_8016F598(int equipment_id);
extern int battle_compute_leader_class_bonus(BattleRosterRecord *target);

extern u8 D_801976D9;
extern s8 g_battle_terrain_movement_modifiers[7][27];
extern s8 g_battle_element_affinity_table[][5];
extern const double D_801F6DD8;
extern const double D_801F6DE0;
extern u8 D_801976DD;
extern u8 D_801976E9;

static inline float battle_element_adjustment(u32 element, BattleRosterRecord *unit)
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

    if (element == 5) {
        return (unit->alignment - 50) * D_801F6DD8;
    }
    if (element == 6) {
        return (50 - unit->alignment) * D_801F6DE0;
    }
    return g_battle_element_affinity_table[element][unit->element];
}

static inline int battle_equipment_adjustment(BattleRosterRecord *defender, BattleRosterRecord *attacker)
{
    int result = 0;

    if (D_801C8D84(attacker)) {
        if (defender->secondary_class_id.word == 20) {
            result = 5;
        } else {
            u8 slot0_flags = D_8016F598(defender->equipment_slot_0);
            u8 slot1_flags = D_8016F598(defender->equipment_slot_1);
            u8 slot2_flags = D_8016F598(defender->equipment_slot_2);
            u8 slot3_flags = D_8016F598(defender->equipment_slot_3);

            if ((slot0_flags | slot1_flags | slot2_flags | slot3_flags) & 1) {
                result = 5;
            }
        }
    }
    return result;
}

static inline int battle_mode_adjustment(BattleRosterRecord *target)
{
    u8 mode = (D_801976D9 & 0x80) ? 15 : D_801976D9;

    if (mode != 15 && mode != 19) {
        return 0;
    }
    if (battle_actor_is_side_zero(target) && (D_801976DD & 8)) {
        return 3;
    }
    if (battle_actor_is_side_one(target) && (D_801976E9 & 8)) {
        return 3;
    }
    return 0;
}

float battle_compute_target_defense_modifier(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    u8 element;
    u32 movement_index;
    u32 mode;
    float adjustment;
    int fatigue_penalty;

    if (actor == (void *)0) {
        return 0.0f;
    }

    element = attack_get_effective_element((u8)actor->action_id, actor->equipment_slot_0,
                                           actor->equipment_slot_1, actor->equipment_slot_2,
                                           actor->equipment_slot_3);
    movement_index = class_get_movement_type(target->primary_class_id.bytes.low,
                                             target->secondary_class_id.bytes.low);
    movement_index = (movement_index - 1) % 7;

    mode = 15;
    if (!(D_801976D9 & 0x80)) {
        mode = D_801976D9;
    }
    mode %= 27;

    adjustment = g_battle_terrain_movement_modifiers[movement_index][mode];
    adjustment += battle_mode_adjustment(target);
    adjustment += battle_element_adjustment(element, target);
    adjustment += battle_equipment_adjustment(target, actor);
    adjustment += battle_compute_leader_class_bonus(target);

    if (target == (void *)0 || target->fatigue < 70) {
        fatigue_penalty = 0;
    } else if (target->fatigue < 80) {
        fatigue_penalty = 5;
    } else if (target->fatigue < 90) {
        fatigue_penalty = 18;
    } else {
        fatigue_penalty = 40;
    }
    return adjustment - fatigue_penalty;
}
