#include "game/army_org.h"

s32 func_000bd154(s32 squad);
s32 func_000ba918(s32 squad);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
void func_000bcee4(s32 squad);
void func_000b3210(s32 squad);

void func_000b8300(u16 squad)
{
    ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
    int slot;
    row->field_1D = func_000bd154(squad);
    if (row->flags & 8) {
        u8 legion = func_000ba918((u8)squad);
        ARMY_ORG_WORKSPACE->legions[legion].field_0A = func_000bd26c(legion);
        ARMY_ORG_WORKSPACE->legions[legion].field_0B = func_000bd318(legion);
        if ((u8)army_org_is_legion_commander_squad(squad)) {
            int commander_legion = func_000ba918((u8)squad);
            ARMY_ORG_WORKSPACE->legions[(u8)commander_legion].capacity = army_org_count_squad_soldier_slots(squad) + 1;
        }
    }
    for (slot = 0; slot < 9; slot++) {
        u8 member = row->members[slot];
        if (member != 0xFF) {
            u8 *flags = &ARMY_ORG_WORKSPACE->members[member].flags;
            if (row->flags & 8) {
                *flags |= 0x20;
            } else {
                *flags &= ~0x20;
            }
        }
    }
    func_000bcee4(squad);
    func_000b3210(squad);
}
