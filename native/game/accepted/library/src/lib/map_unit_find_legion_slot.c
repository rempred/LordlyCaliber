#include "game/army_records.h"

s32 map_unit_find_legion_slot(void *unit)
{
    u32 source_index = ((u8 *)unit)[4];
    s32 row_index;
    for (row_index = 0; row_index < 10; row_index++) {
        LegionRecord *row = &g_legion_records[row_index];
        u32 flags = row->flags;
        s32 slot;
        if (!(flags & 1)) {
            continue;
        }
        if (*(u32 *)unit & 8) {
            if (flags & 0x80) {
                continue;
            }
        } else if (!(flags & 0x80)) {
            continue;
        }
        for (slot = 0; slot < 5; slot++) {
            if (row->squads[slot] == source_index) {
                return slot;
            }
        }
    }
    return -1;
}
