#include "game/army_org.h"

static inline u8 find_legion(u8 squad)
{
    int index;
    int slot;

    for (index = 0; index < ARMY_ORG_ACTIVE_LEGION_LIMIT; index++) {
        ArmyOrgLegion *legion = &army_org_get_workspace()->legions[index];
        if (legion->count != 0) {
            for (slot = 0; slot < ARMY_ORG_LEGION_SQUAD_SLOTS; slot++) {
                if (legion->squads[slot] == squad) {
                    return index;
                }
            }
        }
    }
    return ARMY_ORG_EMPTY_SLOT;
}

s32 army_org_is_legion_commander_squad(u8 squad)
{
    int result = 0;

    if (squad < 0x80 && (army_org_get_workspace()->squads[squad].flags & ARMY_ORG_FLAG_ASSIGNED)) {
        int legion = find_legion(squad);
        if (army_org_get_workspace()->legions[legion].squads[0] == squad) {
            result = 1;
        }
    }
    return result;
}
