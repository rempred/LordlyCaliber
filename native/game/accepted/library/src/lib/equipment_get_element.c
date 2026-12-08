#include "game/character_record.h"
#include "game/equipment_data.h"

#define PLAYER_CHARACTER_RECORDS ((CharacterRecord56 *)0x80193BC0U)

s32 equipment_get_element(s32 equipment_id)
{
    u8 element;

    element = EQUIPMENT_TABLE[(u16)equipment_id].element;
    if (element == 0x10) {
        element = PLAYER_CHARACTER_RECORDS[1].record.element;
    }
    return element;
}
