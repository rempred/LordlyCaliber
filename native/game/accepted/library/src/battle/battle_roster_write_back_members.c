#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"

extern u8 g_player_character_records[];
extern u8 g_scenario_character_records[];

void *battle_roster_lookup_actor(unsigned int actor_index);
s32 battle_is_special_encounter(void);

/* Write back HP, current alignment and status. Army roster rows also retain experience. */
void battle_roster_write_back_members(void)
{
    s32 actor_index;
    BattleRosterRecord *actor;
    u8 *character_bytes;
    BattleSoldierPool *special_member_pool;
    s32 squad_source_index;
    u8 member_index;

    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = battle_roster_lookup_actor(actor_index);
        if (battle_is_special_encounter() != 0 &&
            battle_actor_is_side_one(actor) != 0 &&
            battle_actor_has_flag_9(actor) != 0 &&
            battle_actor_has_flag_1(actor) != 0) {
            actor->hp = 0;
            *(s32 *)((u8 *)actor + 0x40) &= ~2;
        }

        if (actor != 0 && battle_actor_has_flag_12(actor) == 0) {
            if (battle_actor_is_side_zero(actor) != 0) {
                squad_source_index = g_battle_side0_source.squad_index;
            } else {
                squad_source_index = g_battle_side1_source.squad_index;
            }

            if (squad_source_index < 30) {
                special_member_pool = &g_player_soldier_pool;
                character_bytes = g_player_character_records + actor->member_index * 0x38;
            } else {
                special_member_pool = &g_scenario_soldier_pool;
                character_bytes = g_scenario_character_records + actor->member_index * 0x34;
            }

            member_index = actor->member_index;
            if (member_index == 0xFF) {
                continue;
            }

            if (member_index < 100) {
                *(u16 *)(character_bytes + 0x18) = actor->hp;
                character_bytes[0x1B] = actor->alignment;
                if (battle_actor_has_flag_1(actor) != 0) {
                    character_bytes[0x33] |= 4;
                } else {
                    character_bytes[0x33] &= 0xFB;
                }
                if (squad_source_index < 30) {
                    character_bytes[0x35] = actor->experience;
                }
            } else {
                special_member_pool->hp[member_index - 100] = actor->hp;
                if (battle_actor_is_absent_or_has_flag_0(actor) == 0 &&
                    battle_actor_has_flag_1(actor) != 0) {
                    special_member_pool->status_flags[actor->member_index - 100] |= 4;
                } else {
                    special_member_pool->status_flags[actor->member_index - 100] &= 0xFB;
                }
            }
        }
    }
}
