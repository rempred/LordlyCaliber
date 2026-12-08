#include "game/army_org.h"

u8 army_org_count_squad_soldier_slots(u16 squad)
{
    u8 count = 0;
    s32 slot;
    ArmyOrgWorkspace *workspace = army_org_get_workspace();

    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        if (workspace->squads[squad].members[slot] >= ARMY_ORG_SOLDIER_MEMBER_START
            && workspace->squads[squad].members[slot] != ARMY_ORG_EMPTY_SLOT) {
            count++;
        }
    }
    return count;
}
