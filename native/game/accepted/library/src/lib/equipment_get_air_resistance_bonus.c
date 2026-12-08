#include "game/equipment_data.h"

s8 equipment_get_air_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].air_resist;
}
