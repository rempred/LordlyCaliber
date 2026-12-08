#include "game/equipment_data.h"
#include "game/indexed_record_lookup.h"

s8 *item_get_name(s32 item_id)
{
    return ITEM_TABLE[(u16)item_id].name;
}
