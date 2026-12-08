#include "game/army_org.h"

void func_000b85b4(void)
{
    ArmyOrgWorkspace *st = ARMY_ORG_WORKSPACE;
    long new_var;
    ArmyOrgLegion *p = (ArmyOrgLegion *)((u8 *)&st->legions[10] + 4);
    s32 i;
    st->legions[10].field_07 = 1;
    st->legions[10].capacity = 0;
    st->legions[10].count = 0;
    st->legions[10].source = 0xFF;
    st->legions[10].field_0B = 0;
    new_var = 0xFF;
    st->legions[10].field_0C = 0;
    for (i = 4; i >= 0; i--) {
        p->squads[0] = new_var;
        p = (ArmyOrgLegion *)((u8 *)p - 1);
    }
}
