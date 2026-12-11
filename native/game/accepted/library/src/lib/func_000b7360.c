#include "game/army_org.h"

s32 func_000bd26c(s32 row);
void army_org_compact_squad_order(void);
void army_org_compact_legion_order(void);
void func_000badd4(void);
u16 func_000bacec(void);

void func_000b7360(void) {
    s32 i;
    s32 k;
    ArmyOrgLegion *row;
    ArmyOrgSquad *rec;
    u8 u;
    for (i = 0; i < 10; i++) {
        row = &ARMY_ORG_WORKSPACE->legions[i];
        if (row->count == 0) {
            continue;
        }
        for (k = 0; k < 5; k++) {
            u = row->squads[k];
            if (u == 0xFF) {
                continue;
            }
            rec = &ARMY_ORG_WORKSPACE->squads[u];
            if (!(rec->flags & 8)) {
                ARMY_ORG_WORKSPACE->independent_squads--;
                rec->flags |= 8;
            }
        }
        row->field_0A = func_000bd26c((u16)i);
    }
    army_org_compact_squad_order();
    army_org_compact_legion_order();
    func_000badd4();
    func_000bacec();
}
