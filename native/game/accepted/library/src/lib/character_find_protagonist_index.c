#include "game/character_record.h"

u8 character_find_protagonist_index(void)
{
    s32 index;

    for (index = 0; index < 100; index++) {
        if ((u32)(g_player_character_records[index].record.primary_class_id - 0x51) < 3)
            return index;
    }
    return 0xFF;
}
