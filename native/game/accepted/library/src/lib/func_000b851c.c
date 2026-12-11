#include "game/army_org.h"

void func_000b3210(s32 sq);

void func_000b851c(u16 squad) {
    u8 sq = (u8)squad;
    ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[sq];
    s32 k;
    q->flags = 0;
    q->legion = 0xFF;
    q->leader = 0xFF;
    q->source = 0xFF;
    q->item_count = 0;
    q->field_1E = 0;
    q->field_1D = 0;
    for (k = 0; k < 9; k++) {
        q->members[k] = 0xFF;
    }
    for (k = 0; k < 10; k++) {
        q->items[k] = 0;
    }
    func_000b3210(sq);
}
