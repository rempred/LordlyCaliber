#include "game/army_records.h"

extern int stage_squad_get_movement_type(u8 *record);
extern int army_resolve_squad_movement_type(u8, u8, u8, u8, u8);

u8 stage_legion_get_movement_type(u8 *record)
{
    u8 values[5];
    int i;
    unsigned int value;

    for (i = 0; i < 5; i++) {
        /* Preserve the retail base/index order in the address addition. */
        value = *(u8 *)((u32)record + i + 2);
        if (value == 0xFF)
            values[i] = 0;
        else
            values[i] = stage_squad_get_movement_type((u8 *)&g_squad_records[value]);
    }
    return army_resolve_squad_movement_type(values[0], values[1], values[2], values[3], values[4]);
}
