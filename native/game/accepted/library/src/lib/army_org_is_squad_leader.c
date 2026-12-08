#include "game/army_org.h"

static inline u8 find_squad(u8 character)
{
    int index;
    int slot;

    for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        if (squad->leader != ARMY_ORG_EMPTY_SLOT) {
            for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
                if (squad->members[slot] == character) {
                    return index;
                }
            }
        }
    }
    return ARMY_ORG_EMPTY_SLOT;
}

s32 army_org_is_squad_leader(u8 character)
{
    int result = 0;

    if ((ARMY_ORG_WORKSPACE->members + character)->flags & ARMY_ORG_FLAG_ASSIGNED) {
        u8 squad_index = find_squad(character);
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
        if (squad->members[squad->leader] == character) {
            result = 1;
        }
    }
    return result;
}
