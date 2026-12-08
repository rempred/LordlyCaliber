#include "game/equipment_data.h"

/* Extract the equipped item's luck growth bonus. */
s32 equipment_get_luck_growth_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].growth[1] & 3;
}
