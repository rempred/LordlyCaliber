#include "game/army_org.h"

static inline void set_member_flags(u8 squad, u8 flags)
{
    s32 slot;
    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = ARMY_ORG_WORKSPACE->squads[squad].members[slot];
        if ((member != 0) & (member != ARMY_ORG_EMPTY_SLOT)) {
            s32 offset = member * (s32)sizeof(ArmyOrgMember) + (s32)ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members);
            *(g_army_org_workspace + offset) |= flags;
        }
    }
}

void func_000c444c(u8 squad)
{
    set_member_flags(squad, ARMY_ORG_FLAG_ASSIGNED);
    if (ARMY_ORG_WORKSPACE->squads[squad].legion != ARMY_ORG_EMPTY_SLOT) {
        set_member_flags(squad, 0x20);
    }
}
