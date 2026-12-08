#include "game/army_org.h"

int func_000bd154(int sq);

void func_000b7910(u16 sq, u16 v) {
    ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[sq];
    if (q->members[v] != 0xFF) {
        q->leader = v;
    }
    q->field_1D = func_000bd154(sq);
}
