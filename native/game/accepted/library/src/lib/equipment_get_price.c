#include "game/equipment_data.h"

u16 equipment_get_price(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].price;
}
