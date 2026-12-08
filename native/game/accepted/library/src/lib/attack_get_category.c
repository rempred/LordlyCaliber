#include "game/equipment_data.h"

s32 attack_get_category(s32 attack_id)
{
    return ATTACK_TABLE[(u8)attack_id].category;
}
