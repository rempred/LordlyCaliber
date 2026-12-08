#include "game/army_org.h"
#include "game/character_record.h"

u8 class_get_unit_size(int primary, int secondary);

u8 army_org_get_squad_slot_cost(u16 squad)
{
    int slot = 0;
    u8 count = 0;
    ArmyOrgSquad *entry = &ARMY_ORG_WORKSPACE->squads[squad];

    for (; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = entry->members[slot];
        if ((member >= ARMY_ORG_SOLDIER_MEMBER_START) & (member != ARMY_ORG_EMPTY_SLOT)) {
            member = 0;
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            CharacterRecord *record = &g_player_character_records[member].record;
            if (class_get_unit_size(record->primary_class_id, record->secondary_class_id) == 2) {
                count += 2;
            } else {
                count++;
            }
        }
    }
    return count;
}
