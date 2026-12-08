#include "game/equipment_data.h"

/* Extract the equipped item's dexterity growth bonus. */
u32 equipment_get_dexterity_growth_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].growth[1] >> 6;
}
