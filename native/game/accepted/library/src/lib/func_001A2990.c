#include "game/scenario_19c760.h"
#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"
extern s32 D_801F3658;
extern u8 D_801969BA[][11];
extern void *D_8021B444;
extern void *resource_alloc(u32 bytes);

static __inline__ int unit_site(MapUnit *unit)
{
    MapUnit *linked_unit;
    if (!(unit->flags & 0x40))
        return unit->location;
    linked_unit = g_map_unit_ptrs[D_801969BA[func_0012E968(unit)][0]];
    return linked_unit->location;
}

void func_001A2990(s32 site)
{
    MapUnit *unit;
    s32 slot, count;
    for (count = slot = 0; slot < 30; slot++) {
        unit = g_map_unit_ptrs[slot];
        if ((unit->flags & 0x13) == 0x11 && unit->squad_index != D_801F3658)
            count += unit_site(unit) == site;
    }
    D_8021B444 = resource_alloc((count + 1) * sizeof(s32));
    for (count = slot = 0; slot < 30; slot++) {
        unit = g_map_unit_ptrs[slot];
        if ((unit->flags & 0x13) == 0x11 && unit->squad_index != D_801F3658 && unit_site(unit) == site)
            ((s32 *)D_8021B444)[count++] = unit->squad_index;
    }
    ((s32 *)D_8021B444)[count] = -1;
}
