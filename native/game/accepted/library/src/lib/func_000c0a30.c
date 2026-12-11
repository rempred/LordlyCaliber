#include "game/army_org_list_checks.h"
#include "game/army_org_selection_list.h"

u16 func_000c0a30(u8 list, u16 checks, u8 mode)
{
    s32 index;
    s32 available = 0;
    s32 squad_offset;
    ArmyOrgSquad *squad;
    s32 result;
    u8 *flags;

    switch (list) {
    case 0:
        for (index = 0; index < ARMY_ORG_MEMBER_INIT_COUNT; index++) {
            u8 *member_flags = &ARMY_ORG_WORKSPACE->members[index].flags;
            s32 check_result = func_000c01dc(index, checks, mode);
            if (check_result < 0) {
                *member_flags &= 0x7F;
                available++;
            } else if ((check_result != 0) & (check_result != 8)) {
                *member_flags |= 0x80;
            }
        }
        break;
    case 1:
        for (index = 0, squad_offset = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads);
             index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++, squad_offset += sizeof(ArmyOrgSquad)) {
            squad = (ArmyOrgSquad *)(g_army_org_workspace + squad_offset);
            flags = &squad->flags;
            result = func_000bfeec(index, checks, mode);
            if (result < 0) {
                *flags &= 0x7F;
                available++;
            } else if ((result != 0) & (result != 4)) {
                *flags |= 0x80;
            }
        }
        break;
    case 3: {
        s32 selected_squad = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
        squad = &ARMY_ORG_WORKSPACE->squads[selected_squad];
        for (index = 0; index < ARMY_ORG_SQUAD_FORMATION_SLOTS; index++) {
            u8 member = squad->members[index];
            if (member != ARMY_ORG_EMPTY_SLOT) {
                u8 *member_flags;
                s32 check_result;
                if (member >= ARMY_ORG_SOLDIER_MEMBER_START) {
                    member_flags = &ARMY_ORG_WORKSPACE->members[0].flags;
                } else {
                    member_flags = &ARMY_ORG_WORKSPACE->members[member].flags;
                }
                check_result = func_000c01dc(member, checks, mode);
                if (check_result < 0) {
                    *member_flags &= 0x7F;
                    available++;
                } else if ((check_result != 0) & (check_result != 8)) {
                    *member_flags |= 0x80;
                }
            }
        }
        break;
    }
    }
    return available;
}
