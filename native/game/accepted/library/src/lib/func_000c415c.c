#include "game/army_org.h"
#include "game/character_record.h"

s32 func_000bba9c(void *entry);
u8 func_000bea90(u8 squad);

u16 func_000c415c(void)
{
    s32 index;
    s32 count;

    for (index = 0, count = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        if (func_000bea90(index)) {
            squad->flags |= 0x80;
        } else if (squad->leader != ARMY_ORG_EMPTY_SLOT) {
            if (squad->flags & ARMY_ORG_FLAG_LOCKED) {
                squad->flags |= 0x80;
            } else if (!(squad->flags & 2)) {
                CharacterRecord *leader = &g_player_character_records[squad->members[squad->leader]].record;
                if (!(u8)func_000bba9c(leader)) {
                    squad->flags |= 0x80;
                } else {
                    count++;
                }
            }
        }
    }
    return count;
}

