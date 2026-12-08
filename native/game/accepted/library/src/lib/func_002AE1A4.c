#include "game/battle_roster_record.h"
#include "game/class_comparison.h"
#include "game/class_field_lookups.h"

extern u8 D_80193BD1[][0x38];
extern u8 D_80193BD2[][0x38];

int func_002AE1A4(u8 class_id, BattleRosterRecord *actor)
{
    u8 member, primary_class, alternate_class;

    for (member = 0; member < 100; member++) {
        if (class_ids_are_equivalent(D_80193BD1[member][0], class_id) == 1) {
            break;
        }
    }
    if (member >= 100) {
        return 1;
    }
    primary_class = D_80193BD1[member][0];
    alternate_class = D_80193BD2[member][0];
    battle_roster_init_actor_from_army_member(actor, member);
    if (actor->equipment_slot_0 == 0) {
        actor->equipment_slot_0 = class_get_default_equipment_slot_0(primary_class, alternate_class);
    }
    if (actor->equipment_slot_1 == 0) {
        actor->equipment_slot_1 = class_get_default_equipment_slot_1(primary_class, alternate_class);
    }
    if (actor->equipment_slot_2 == 0) {
        actor->equipment_slot_2 = class_get_default_equipment_slot_2(primary_class, alternate_class);
    }
    if (actor->equipment_slot_3 == 0) {
        actor->equipment_slot_3 = class_get_default_equipment_slot_3(primary_class, alternate_class);
    }
    if (actor->equipment_slot_0 == 0xE9) {
        actor->equipment_slot_0 += actor->element;
    }
    if (actor->equipment_slot_1 == 0xE9) {
        actor->equipment_slot_1 += actor->element;
    }
    if (actor->equipment_slot_2 == 0xE9) {
        actor->equipment_slot_2 += actor->element;
    }
    if (actor->equipment_slot_3 == 0xE9) {
        actor->equipment_slot_3 += actor->element;
    }
    return 0;
}
