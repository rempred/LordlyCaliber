#include "game/battle_roster_record.h"
#include "game/character_record.h"

extern void func_80093380(void *destination, u32 size);

static inline int actor_has_secondary_class_one(BattleRosterRecord *actor)
{
    if (!actor) {
        return 0;
    }
    return actor->secondary_class_id.word == 1;
}

/* Initialize a battle actor from a scenario roster member. */
void battle_roster_init_actor_from_scenario_member(BattleRosterRecord *actor, int member_index)
{
    CharacterRecord *scenario_character = &g_scenario_character_records[member_index];
    u32 secondary_class_id;

    func_80093380(actor, sizeof(*actor));
    actor->primary_class_id.word = scenario_character->primary_class_id;
    secondary_class_id = scenario_character->secondary_class_id;
    actor->member_index = member_index;
    actor->secondary_class_id.word = secondary_class_id;
    actor->level = scenario_character->level;
    actor->element = scenario_character->element;
    actor->max_hp = scenario_character->max_hp;
    actor->hp = scenario_character->hp;
    actor->strength = scenario_character->strength;
    actor->vitality = scenario_character->vitality;
    actor->intelligence = scenario_character->intelligence;
    actor->mentality = scenario_character->mentality;
    actor->agility = scenario_character->agility;
    actor->dexterity = scenario_character->dexterity;
    actor->luck = scenario_character->luck;
    /* Keep a reference copy of the starting alignment. */
    actor->alignment = actor->reference_alignment = scenario_character->alignment;
    actor->equipment_slot_0 = scenario_character->equipment_slot_0;
    actor->equipment_slot_1 = scenario_character->equipment_slot_1;
    actor->equipment_slot_2 = scenario_character->equipment_slot_2;
    actor->equipment_slot_3 = scenario_character->equipment_slot_3;
    actor->fatigue = scenario_character->fatigue;
    if (actor_has_secondary_class_one(actor)) {
        actor->fatigue = 0;
    }
    if (scenario_character->status_flags & 2) {
        actor->battle_flags |= 0x200;
    }
    if (scenario_character->status_flags & 4) {
        actor->battle_flags |= 2;
    }
    actor->battle_flags |= 0x500;
}
