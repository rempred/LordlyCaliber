#include "game/army_org.h"
#include "game/scenario_item_views.h"

s32 army_org_find_squad_legion(s32 squad);
void func_000b7164(u16 legion);
void func_000b77f0(u16 member);
s32 inventory_find_item_index(s32 item);
void army_org_compact_squad_order(void);
u16 func_000bacec(void);

void func_000b6fe8(u16 squad_index)
{
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    s32 slot;

    if (squad->flags & ARMY_ORG_FLAG_ASSIGNED) {
        u8 legion = army_org_find_squad_legion((u8)squad_index);
        if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == squad_index) {
            func_000b7164(legion);
        }
    }
    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        if (squad->members[slot] != ARMY_ORG_EMPTY_SLOT) {
            func_000b77f0(squad->members[slot]);
            squad->members[slot] = ARMY_ORG_EMPTY_SLOT;
        }
    }
    for (slot = 0; slot < ARMY_ORG_SQUAD_ITEM_SLOTS; slot++) {
        if (squad->items[slot]) {
            u16 inventory_index = inventory_find_item_index(squad->items[slot]);
            g_item_inventory[inventory_index].field02--;
            squad->items[slot] = 0;
        }
    }
    squad->leader = ARMY_ORG_EMPTY_SLOT;
    squad->number = 0;
    squad->flags = 0;
    if (squad_index != ARMY_ORG_PLAYER_SQUAD_LIMIT) {
        ARMY_ORG_WORKSPACE->independent_squads--;
        ARMY_ORG_WORKSPACE->squad_count--;
    }
    army_org_compact_squad_order();
    func_000bacec();
}
