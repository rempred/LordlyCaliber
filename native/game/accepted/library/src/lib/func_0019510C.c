#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern s32 D_801F3658;
extern u8 D_801969BA[][11];
extern s32 *D_8021B324;
extern void *resource_alloc(u32 bytes);

static __inline__ s32 unit_location(MapUnit *unit)
{
    if (!(unit->flags & 0x40)) {
        return unit->location;
    }
    return g_map_unit_ptrs[D_801969BA[func_0012E968(unit)][0]]->location;
}

void func_0019510C(s32 location)
{
    s32 index, count;
    MapUnit *unit;

    for (index = 0, count = 0; index < 30; ++index) {
        unit = g_map_unit_ptrs[index];
        if ((unit->flags & 0x13) == 0x11 && unit->squad_index != D_801F3658) {
            count += unit_location(unit) == location;
        }
    }
    D_8021B324 = resource_alloc((count + 1) * sizeof(*D_8021B324));
    for (index = 0, count = 0; index < 30; ++index) {
        unit = g_map_unit_ptrs[index];
        if ((unit->flags & 0x13) == 0x11 && unit->squad_index != D_801F3658
            && unit_location(unit) == location) {
            D_8021B324[count++] = unit->squad_index;
        }
    }
    D_8021B324[count] = -1;
}
