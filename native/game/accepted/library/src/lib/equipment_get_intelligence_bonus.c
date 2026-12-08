#include "game/equipment_data.h"

/* g_player_character_records[1].record.intelligence */
extern u16 D_80193C18;

s8 equipment_get_intelligence_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C18 / 20;
    } else {
        bonus = g_equipment_table[equipment_id].intelligence;
    }
    return bonus;
}
