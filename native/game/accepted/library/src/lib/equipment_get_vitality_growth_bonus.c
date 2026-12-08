#include "game/equipment_data.h"

/* Extract the equipped item's vitality growth bonus. */
s32 equipment_get_vitality_growth_bonus(s32 equipment_id)
{
    return (EQUIPMENT_TABLE[(u16)equipment_id].growth[1] >> 4) & 3;
}
