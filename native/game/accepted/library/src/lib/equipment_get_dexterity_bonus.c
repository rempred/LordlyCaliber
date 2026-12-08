#include "game/equipment_data.h"

/* g_player_character_records[1].record.dexterity */
extern u16 D_80193C1E;

s8 equipment_get_dexterity_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C1E / 20;
    } else {
        bonus = g_equipment_table[equipment_id].dexterity;
    }
    return bonus;
}
