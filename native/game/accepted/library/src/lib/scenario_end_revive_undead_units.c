#include "game/character_record.h"
#include "game/scenario_1b_scene.h"

/* Restores full HP to undead player characters (Male/Female Zombie, Skeleton,
 * Ghost) during the scenario-end sequence. */
void scenario_end_revive_undead_units(void)
{
    s32 member;

    for (member = 1; member < PLAYER_CHARACTER_UNDEAD_REVIVE_LIMIT; member++) {
        CharacterRecord *character = &g_player_character_records[member].record;
        if (character->primary_class_id != CLASS_ID_NONE) {
            s32 secondary_class = character->secondary_class_id;
            if (secondary_class < CLASS_ID_UNDEAD_END) {
                if (secondary_class < CLASS_ID_UNDEAD_FIRST) {
                    continue;
                }
                character->hp = character->max_hp;
            }
        }
    }
}
