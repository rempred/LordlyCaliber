#include "game/army_org.h"

s32 army_org_get_squad_movement_type(s32 squad);
s32 army_org_find_squad_legion(s32 squad);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
void army_org_update_squad_item_capacity(s32 squad);
void func_000b3210(s32 squad);

void army_org_refresh_squad(u16 squad)
{
    ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
    int slot;
    row->field_1D = army_org_get_squad_movement_type(squad);
    if (row->flags & 8) {
        u8 legion = army_org_find_squad_legion((u8)squad);
        ARMY_ORG_WORKSPACE->legions[legion].field_0A = func_000bd26c(legion);
        ARMY_ORG_WORKSPACE->legions[legion].field_0B = func_000bd318(legion);
        if ((u8)army_org_is_legion_commander_squad(squad)) {
            int commander_legion = army_org_find_squad_legion((u8)squad);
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
    army_org_update_squad_item_capacity(squad);
    func_000b3210(squad);
}
