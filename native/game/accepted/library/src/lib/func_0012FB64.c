#include "game/map_unit.h"

typedef struct RuntimeUnit {
    u32 flags;
    u8 field_04_to_A7[0xA4];
    s32 *field_A8;
} RuntimeUnit;

s32 func_0012FB64(RuntimeUnit *unit, s32 index)
{
    s32 *list = unit->field_A8;
    /* Naming the -1 terminator before the search preserves its retail
     * lifetime with the pinned compiler. Keep the unit-table query after
     * the search so its address calculation stays on the matched path. */
    s32 sentinel = -1;

    if (list == 0) return 0;
    {
        s32 *cursor;

        for (cursor = list;; cursor++) {
            s32 value = *cursor;
            if (value == sentinel) return 0;
            if (value == index) break;
        }
        return (g_map_unit_ptrs[index]->flags & 0x31) == 0x31;
    }
}
