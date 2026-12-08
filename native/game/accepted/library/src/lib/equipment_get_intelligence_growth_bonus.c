#include "game/equipment_data.h"

/* Extract the equipped item's intelligence growth bonus. */
s32 equipment_get_intelligence_growth_bonus(s32 equipment_id)
{
    return (EQUIPMENT_TABLE[(u16)equipment_id].growth[0] >> 2) & 3;
}
