#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

s32 func_0012DB2C(void *unit)
{
    LegionRecord *row = &g_legion_records[func_0012E968(unit)];
    s32 slot;

    for (slot = 0; slot < 5; slot++) {
        u32 member = row->squads[slot];
        if (member != 0xFF) {
            if (g_map_unit_ptrs[member]->flags & 0x00020000) {
                return 1;
            }
        }
    }
    return 0;
}
