#include "game/equipment_data.h"

/* g_player_character_records[1].record.mentality */
extern u16 D_80193C1A;

s8 equipment_get_mentality_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C1A / 20;
    } else {
        bonus = g_equipment_table[equipment_id].mentality;
    }
    return bonus;
}
