#include "game/equipment_data.h"

/* g_player_character_records[1].record.strength */
extern u16 D_80193C14;

s8 equipment_get_strength_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C14 / 20;
    } else {
        bonus = g_equipment_table[equipment_id].strength;
    }
    return bonus;
}
