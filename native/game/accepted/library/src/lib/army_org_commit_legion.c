#include "game/army_org.h"
#include "common/bcopy.h"

void func_000c43d8(u8 squad);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
void army_org_compact_legion_order(void);
u8 func_000da69c(void);

void army_org_commit_legion(u16 legion)
{
    int slot;
    ArmyOrgLegion *row;
    bcopy(&ARMY_ORG_WORKSPACE->legions[10], &ARMY_ORG_WORKSPACE->legions[legion], sizeof(ArmyOrgLegion));
    for (slot = 0; slot < 5; slot++) {
        u8 squad = ARMY_ORG_WORKSPACE->legions[legion].squads[slot];
        if (squad != 0xFF) {
            ARMY_ORG_WORKSPACE->squads[squad].legion = legion;
            if (!(ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
                ARMY_ORG_WORKSPACE->independent_squads--;
            }
            ARMY_ORG_WORKSPACE->squads[squad].flags |= 8;
            func_000c43d8(squad);
        }
    }
    ARMY_ORG_WORKSPACE->legion_count++;
    row = &ARMY_ORG_WORKSPACE->legions[legion];
    row->number = func_000da69c();
    row->flags = 0;
    row->field_07 = 1;
    row->field_0A = func_000bd26c(legion);
    row->field_0B = func_000bd318(legion);
    army_org_compact_legion_order();
}
