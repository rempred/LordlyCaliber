#include "game/equipment_data.h"

char *attack_get_name(s32 attack_id)
{
    return ATTACK_TABLE[(u8)attack_id].name;
}
