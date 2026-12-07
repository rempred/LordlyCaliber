#include "game/scenario_19c760.h"
#include "common/types.h"
#include "game/unit_record_lookup.h"

typedef struct {
    u32 flags;
    u8 index;
    u8 pad05[0x6f];
    s32 site;
} ScenarioUnit;
extern u32 *D_801F0CB0[];
extern s32 D_801F3658;
extern u8 D_801969BA[][11];
extern void *D_8021B444;
extern void *resource_alloc(u32 bytes);

static __inline__ int unit_site(ScenarioUnit *unit)
{
    ScenarioUnit *linked_unit;
    if (!(unit->flags & 0x40))
        return unit->site;
    linked_unit = (ScenarioUnit *)D_801F0CB0[D_801969BA[func_0012E968(unit)][0]];
    return linked_unit->site;
}

void func_001A2990(s32 site)
{
    ScenarioUnit *unit;
    s32 slot, count;
    for (count = slot = 0; slot < 30; slot++) {
        unit = (ScenarioUnit *)D_801F0CB0[slot];
        if ((unit->flags & 0x13) == 0x11 && unit->index != D_801F3658)
            count += unit_site(unit) == site;
    }
    D_8021B444 = resource_alloc((count + 1) * sizeof(s32));
    for (count = slot = 0; slot < 30; slot++) {
        unit = (ScenarioUnit *)D_801F0CB0[slot];
        if ((unit->flags & 0x13) == 0x11 && unit->index != D_801F3658 && unit_site(unit) == site)
            ((s32 *)D_8021B444)[count++] = unit->index;
    }
    ((s32 *)D_8021B444)[count] = -1;
}
