#include "game/army_org.h"

void func_000da730(void) {
    ArmyOrgWorkspace *s = ARMY_ORG_WORKSPACE;
    s32 none;
    s32 i;
    s->legions[10].capacity = 0;
    s->legions[10].count = 0;
    s->legions[10].field_07 = 0;
    none = 0xFF;
    s->legions[10].source = 0xFF;
    s->legions[10].field_0B = 0;
    s->legions[10].field_0C = 0;
    s->legions[10].number = 0;
    {
        ArmyOrgLegion *p = (ArmyOrgLegion *)((u8 *)&s->legions[10] + 4);
        for (i = 4; i >= 0; i--) {
            p->squads[0] = none;
            p = (ArmyOrgLegion *)((u8 *)p - 1);
        }
    }
}
