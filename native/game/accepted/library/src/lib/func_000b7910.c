#include "game/army_org.h"

int army_org_get_squad_movement_type(int sq);

void func_000b7910(u16 sq, u16 v) {
    ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[sq];
    if (q->members[v] != 0xFF) {
        q->leader = v;
    }
    q->field_1D = army_org_get_squad_movement_type(sq);
}
