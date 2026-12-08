#include "game/equipment_data.h"

u8 equipment_get_category(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].category;
}
