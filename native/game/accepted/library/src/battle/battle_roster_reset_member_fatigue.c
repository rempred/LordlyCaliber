#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/character_record.h"

s32 battle_actor_is_side_zero(void *);
s32 battle_actor_secondary_class_is_one(void *);
s32 battle_actor_is_absent_or_has_flag_0(void *);
s32 battle_actor_has_flag_1(void *);
void *battle_roster_lookup_actor(unsigned int index);

/* Reset fatigue on the persistent characters represented by eligible battle actors. */
void battle_roster_reset_member_fatigue(void)
{
    s32 actor_index;
    s32 squad_source_index;
    s32 uses_army_roster;
    BattleRosterRecord *actor;
    CharacterRecord *character;

    actor_index = 0;
    do {
        actor = battle_roster_lookup_actor(actor_index);
        if ((actor != 0) &&
            (battle_actor_secondary_class_is_one(actor) == 0) &&
            (battle_actor_has_flag_12(actor) == 0) &&
            ((battle_actor_is_absent_or_has_flag_0(actor) != 0) ||
             (battle_actor_has_flag_1(actor) != 0) ||
            (actor->hp == 0))) {
            if (battle_actor_is_side_zero(actor) != 0) {
                squad_source_index = g_battle_side0_source.squad_index;
                uses_army_roster = squad_source_index < 0x1E;
            } else {
                squad_source_index = g_battle_side1_source.squad_index;
                uses_army_roster = squad_source_index < 0x1E;
            }

            if (uses_army_roster != 0) {
                character = &g_player_character_records[actor->member_index].record;
            } else {
                character = &g_scenario_character_records[actor->member_index];
            }
            character->fatigue = 0;
        }
        actor_index++;
    } while (actor_index < 0x14);
}
