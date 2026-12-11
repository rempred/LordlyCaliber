#include "game/army_org.h"
#include "game/character_record.h"


s32 func_000bba9c(void *entry);
u8 class_get_leadership(s32 primary_class, s32 secondary_class);

u16 func_000c4058(void)
{
    s32 index;
    u16 count;

    for (index = 0, count = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        u8 leader_slot = squad->leader;

        if (leader_slot != ARMY_ORG_EMPTY_SLOT) {
            u8 member = squad->members[leader_slot];
            if (squad->flags & ARMY_ORG_FLAG_LOCKED) {
                squad->flags |= 0x80;
            } else {

                if (class_get_leadership(g_player_character_records[member].record.primary_class_id, g_player_character_records[member].record.secondary_class_id) != 2) {
                    squad->flags |= 0x80;
                } else if (!(u8)func_000bba9c(&g_player_character_records[member].record)) {
                    squad->flags |= 0x80;
                } else {
                    count++;
                }
            }
        }
    }
    return count;
}


