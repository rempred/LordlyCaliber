#include "game/character_record.h"

u8 func_00041e80(void)
{
    s32 index;

    for (index = 0; index < 100; index++) {
        if ((u32)(D_80193BC0[index].record.primary_class_id - 0x51) < 3)
            return index;
    }
    return 0xFF;
}
