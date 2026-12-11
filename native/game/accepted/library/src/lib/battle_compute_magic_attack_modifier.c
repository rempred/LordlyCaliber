#include "common/types.h"
#include "game/battle_roster_types.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

extern u8 D_801C9FA4(int formation_row);
extern int D_801C8D84(BattleRosterRecord *target);
extern int D_8016F580(int equipment_id);
extern int battle_compute_leader_class_bonus(BattleRosterRecord *actor);
extern u16 D_801C8FB8(void *actor);

extern s8 D_801F6A44[][7];
extern u8 D_801976D9;
extern s8 g_battle_terrain_movement_modifiers[7][27];
extern s8 g_battle_element_affinity_table[][5];
extern s8 g_battle_attack_row_modifiers[][3];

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

    if (element == 5) {
        return (actor->alignment - 50) * 0.1;
    }
    if (element == 6) {
        return (50 - actor->alignment) * 0.1;
    }
    return g_battle_element_affinity_table[element][actor->element];
}

static inline int battle_equipment_adjustment(BattleRosterRecord *actor, BattleRosterRecord *target)
{
    int result = 0;

    if (D_801C8D84(target)) {
        if (actor->secondary_class_id.word == 20) {
            result = 5;
        } else {
            u8 slot0_flags = D_8016F580(actor->equipment_slot_0);
            u8 slot1_flags = D_8016F580(actor->equipment_slot_1);
            u8 slot2_flags = D_8016F580(actor->equipment_slot_2);
            u8 slot3_flags = D_8016F580(actor->equipment_slot_3);

            if ((slot0_flags | slot1_flags | slot2_flags | slot3_flags) & 1) {
                result = 5;
            }
        }
    }
    return result;
}

static inline int battle_equipment_element_adjustment(BattleRosterRecord *actor)
{
    u8 element = attack_get_effective_element((u8)actor->action_id, actor->equipment_slot_0,
                                              actor->equipment_slot_1, actor->equipment_slot_2,
                                              actor->equipment_slot_3);
    u8 equipment_element = equipment_get_element(D_801C8FB8(actor));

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

float battle_compute_magic_attack_modifier(BattleRosterRecord *actor, BattleRosterRecord *target)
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

    movement_index = (movement_index - 1) % 7;
    if (!(D_801976D9 & 0x80)) {
        mode = D_801976D9;
    }
    mode %= 27;

    adjustment = g_battle_terrain_movement_modifiers[movement_index][mode];
    adjustment += battle_element_adjustment(element, actor);
    adjustment += battle_equipment_element_adjustment(actor);
    formation = D_801C9FA4(actor->formation_row);
    adjustment += g_battle_attack_row_modifiers[(u8)attack_get_category((u8)actor->action_id)][formation];
    adjustment += battle_equipment_adjustment(actor, target);
    adjustment += battle_compute_leader_class_bonus(actor);

    if (actor == (void *)0 || actor->fatigue < 70) {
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
