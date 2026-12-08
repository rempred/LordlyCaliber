#include "game/army_org.h"

void func_000c43d8(u8 squad);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
void func_000bb0cc(void);
void func_000bafa0(void);
void func_000badd4(void);
u16 func_000bacec(void);

void func_000da964(u16 legion)
{
    int slot;
    ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[legion];
    for (slot = 0; slot < 5; slot++) {
        u8 squad = row->squads[slot];
        if (squad != 0xFF) {
            ARMY_ORG_WORKSPACE->squads[squad].legion = legion;
            if (!(ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
                ARMY_ORG_WORKSPACE->independent_squads--;
            }
            ARMY_ORG_WORKSPACE->squads[squad].flags |= 8;
            func_000c43d8(squad);
        }
    }
    row->field_0A = func_000bd26c(legion);
    row->field_0B = func_000bd318(legion);
    func_000bafa0();
    func_000bb0cc();
    func_000badd4();
    func_000bacec();
}
