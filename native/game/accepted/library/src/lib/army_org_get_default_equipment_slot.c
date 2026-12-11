#include "game/character_record.h"
#include "game/character_equipment.h"

/* Get class equipment for the selected character and callback slot. */
u16 army_org_get_default_equipment_slot(s32 table_mode, u8 character_index, u8 slot)
{
    const CharacterRecord *character;
    u32 equipment_id;

    if ((table_mode & 0xFF) == 0) {
        character = &g_player_character_records[character_index].record;
    } else {
        character = &g_scenario_character_records[character_index];
    }

    if (slot == 0) {
        equipment_id = 0;
    } else {
        equipment_id = g_army_org_default_equipment_getters[slot - 1](
            character->primary_class_id, character->secondary_class_id);
    }
    return (u16)equipment_id;
}
