#include "game/army_org.h"
#include "common/bcopy.h"

u8 func_000b8600(void);
u8 func_000b8634(void);
s32 func_000bd154(s32 squad);
s32 func_000ba918(s32 squad);
void func_000bcee4(s32 squad);
void func_000bafa0(void);
u16 func_000baad4(void);
u16 func_000bacec(void);

void func_000b75c8(s32 selected)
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
        draft->field_1D = func_000bd154(30);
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
        int legion = func_000ba918((u8)selected);
        ARMY_ORG_WORKSPACE->legions[(u8)legion].capacity = army_org_count_squad_soldier_slots(selected) + 1;
    }
    func_000bcee4((u16)squad);
    func_000bafa0();
    func_000baad4();
    func_000bacec();
}
