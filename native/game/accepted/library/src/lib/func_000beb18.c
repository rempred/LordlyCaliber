#include "game/army_org.h"

static inline u8 find_legion(u8 squad)
{
    int index, slot;
    for (index = 0; index < 10; index++) {
        ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[index];
        if (row->count != 0) {
            for (slot = 0; slot < 5; slot++) {
                if (row->squads[slot] == squad) {
                    return index;
                }
            }
        }
    }
    return 0xFF;
}

static inline u8 find_squad(u8 character)
{
    int index, slot;
    for (index = 0; index < 30; index++) {
        ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[index];
        if (row->leader != 0xFF) {
            for (slot = 0; slot < 9; slot++) {
                if (row->members[slot] == character) {
                    return index;
                }
            }
        }
    }
    return 0xFF;
}

static inline int is_commander_squad(u8 squad)
{
    int result = 0;
    if (squad < 0x80 && (ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
        int legion = find_legion(squad);
        if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == squad) {
            result = 1;
        }
    }
    return result;
}

s32 func_000beb18(u8 character)
{
    int result = 0;
    if ((character != 0xFF) & (character >= 100)) {
        if (((ArmyOrgWorkspace *)(g_army_org_workspace + character * sizeof(ArmyOrgMember)))->members[0].flags & 0x20) {
            if ((u8)is_commander_squad(find_squad(character))) {
                result = 1;
            }
        }
    }
    return result;
}
