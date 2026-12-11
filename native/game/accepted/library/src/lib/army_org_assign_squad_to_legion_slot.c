#include "game/army_org.h"

u16 func_000bacec(void);
void func_000daa84(u8 g, u8 slot);

void army_org_assign_squad_to_legion_slot(u16 g, u16 sq, u16 slot) {
    ArmyOrgLegion *gr = &ARMY_ORG_WORKSPACE->legions[g];
    if (gr->squads[slot] != 0xFF) {
        ARMY_ORG_WORKSPACE->squads[gr->squads[slot]].legion = 0xFF;
        func_000daa84(g, slot);
        if (ARMY_ORG_WORKSPACE->squads[gr->squads[slot]].flags & 8) {
            ARMY_ORG_WORKSPACE->independent_squads++;
        }
        ARMY_ORG_WORKSPACE->squads[gr->squads[slot]].flags = 0;
        gr->count--;
        func_000bacec();
    }
    if (slot == 0) {
        gr->capacity = army_org_count_squad_soldier_slots(sq) + 1;
    }
    ARMY_ORG_WORKSPACE->squads[sq].legion = g;
    gr->count++;
    gr->squads[slot] = sq;
    ARMY_ORG_WORKSPACE->squads[sq].flags |= 0x82;
}
