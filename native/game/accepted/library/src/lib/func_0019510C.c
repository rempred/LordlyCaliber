#include "common/types.h"
#include "game/runtime_unit_source.h"
#include "game/unit_record_lookup.h"

extern RuntimeUnitSource *D_801F0CB0[];
extern s32 D_801F3658;
extern u8 D_801969BA[][11];
extern s32 *D_8021B324;
extern void *resource_alloc(u32 bytes);

static __inline__ s32 unit_location(RuntimeUnitSource *unit)
{
    if (!(unit->flags & 0x40)) {
        return unit->field74;
    }
    return D_801F0CB0[D_801969BA[func_0012E968(unit)][0]]->field74;
}

void func_0019510C(s32 location)
{
    s32 index, count;
    RuntimeUnitSource *unit;

    for (index = 0, count = 0; index < 30; ++index) {
        unit = D_801F0CB0[index];
        if ((unit->flags & 0x13) == 0x11 && unit->source_index != D_801F3658) {
            count += unit_location(unit) == location;
        }
    }
    D_8021B324 = resource_alloc((count + 1) * sizeof(*D_8021B324));
    for (index = 0, count = 0; index < 30; ++index) {
        unit = D_801F0CB0[index];
        if ((unit->flags & 0x13) == 0x11 && unit->source_index != D_801F3658
            && unit_location(unit) == location) {
            D_8021B324[count++] = unit->source_index;
        }
    }
    D_8021B324[count] = -1;
}
