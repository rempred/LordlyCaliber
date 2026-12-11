#include "game/army_org.h"
#include "common/bcopy.h"

u8 func_000b8600(void);
u8 func_000b8634(void);
s32 army_org_get_squad_movement_type(s32 squad);
s32 army_org_find_squad_legion(s32 squad);
void army_org_update_squad_item_capacity(s32 squad);
void army_org_compact_squad_order(void);
u16 func_000baad4(void);
u16 func_000bacec(void);

void army_org_commit_squad(s32 selected)
{
    int squad;
    int slot;
    if (selected >= 0x80) return;
    if (selected == 30) {
        ArmyOrgSquad *draft;
        int item;
        squad = func_000b8600();
        draft = &ARMY_ORG_WORKSPACE->squads[30];
        draft->number = func_000b8634();
        draft->legion = 0xFF;
        draft->item_count = 0;
        draft->source = 0xFF;
        draft->field_1F = 0;
        draft->field_1E = 0;
        draft->flags = 0;
        draft->field_1D = army_org_get_squad_movement_type(30);
        for (item = 9; item >= 0; item--) {
            draft->items[item] = 0;
        }
        bcopy((u8 *)&ARMY_ORG_WORKSPACE->squads[30], (u8 *)&ARMY_ORG_WORKSPACE->squads[(u16)squad], sizeof(ArmyOrgSquad));
        ARMY_ORG_WORKSPACE->independent_squads++;
        ARMY_ORG_WORKSPACE->squad_count++;
    } else {
        squad = selected;
    }
    for (slot = 0; slot < 9; slot++) {
        u8 member = ARMY_ORG_WORKSPACE->squads[(u16)squad].members[slot];
        u8 *flags = &ARMY_ORG_WORKSPACE->members[member].flags;
        if (member != 0xFF && !(*flags & 8)) {
            *flags &= 0x7F;
            if (*flags & 0x40) {
                *flags |= 0x48;
            } else {
                *flags |= 8;
                ARMY_ORG_WORKSPACE->free_members--;
            }
            if (ARMY_ORG_WORKSPACE->squads[(u16)squad].legion != 0xFF) {
                *flags |= 0x20;
            }
        }
    }
    if (selected != 30 && (u8)army_org_is_legion_commander_squad(selected)) {
        int legion = army_org_find_squad_legion((u8)selected);
        ARMY_ORG_WORKSPACE->legions[(u8)legion].capacity = army_org_count_squad_soldier_slots(selected) + 1;
    }
    army_org_update_squad_item_capacity((u16)squad);
    army_org_compact_squad_order();
    func_000baad4();
    func_000bacec();
}
