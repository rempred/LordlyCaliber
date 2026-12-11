#include "game/army_org.h"

void army_org_compact_legion_order(void);
void func_000badd4(void);

void func_000b7164(u16 r) {
    ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[r];
    s32 c;
    s32 k;
    u8 u;
    u8 m;
    ArmyOrgSquad *rec;
    s32 o;
    for (c = 0; c < 5; c++) {
        u = row->squads[c];
        if (u == 0xFF) {
            continue;
        }
        rec = &ARMY_ORG_WORKSPACE->squads[u];
        rec->flags = 0;
        rec->legion = 0xFF;
        row->squads[c] = 0xFF;
        ARMY_ORG_WORKSPACE->independent_squads++;
        for (k = 0; k < 9; k++) {
            m = rec->members[k];
            if (m != 0xFF) {
                o = m * sizeof(ArmyOrgMember);
                ((ArmyOrgWorkspace *)(g_army_org_workspace + o))->members[0].flags &= ~0x20;
            }
        }
    }
    row->count = 0;
    row->number = 0;
    row->flags = 0;
    ARMY_ORG_WORKSPACE->legion_count--;
    army_org_compact_legion_order();
    func_000badd4();
}
