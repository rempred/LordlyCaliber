#include "common/types.h"
#include "game/stage_map_selection.h"
#include "game/unit_record_lookup.h"

typedef struct {
    u32 flags;
    u8 source_index;
} UnitEntry;

extern UnitEntry *D_801F0CB0[];
extern u8 D_801971F1[][25], D_801969BA[][11];
extern s32 func_0012F010(s32 index);
extern void *resource_alloc(u32 bytes);

static __inline__ int members_available(u8 *member)
{
    int i;
    for (i = 0; i < 5; ++i)
        if (member[i] != 0xff && !func_0012DA10(D_801F0CB0[member[i]]))
            return 0;
    return 1;
}

s32 *func_0010CEC0(void)
{
    s32 count = 0, index = 0;
    /* These two passes independently scan the five-member rows. */
    u8 *fill_rows = (u8 *)D_801969BA;
    s32 *indices;
    UnitEntry *unit;
    u32 flags;
    u8 *count_rows = (u8 *)D_801969BA;

    for (; index < 30; ++index) {
        unit = D_801F0CB0[index];
        flags = unit->flags;
        if ((flags & 0x19) == 0x18) {
            if ((flags & 0x40) && (!(D_801971F1[unit->source_index][0] & 2) ||
                    !members_available(count_rows + func_0012E968(unit) * 11)))
                continue;
            if (func_0012F010(index)) continue;
        } else {
            if ((flags & 0x39) != 0x19 || func_0012F010(index) || (unit->flags & 0xc0) == 0x40)
                continue;
        }
        if (func_0012DA10(unit) && !func_0012DA9C(unit))
            ++count;
    }
    if (count != 0) {
        indices = resource_alloc((count + 1) * sizeof(*indices));
        count = 0;
        for (index = 0; index < 30; ++index) {
            unit = D_801F0CB0[index];
            flags = unit->flags;
            if ((flags & 0x19) == 0x18) {
                if ((flags & 0x40) && (!(D_801971F1[unit->source_index][0] & 2) ||
                    !members_available(fill_rows + func_0012E968(unit) * 11)))
                    continue;
                if (func_0012F010(index)) continue;
            } else {
                if ((flags & 0x39) != 0x19 || func_0012F010(index) || (unit->flags & 0xc0) == 0x40)
                    continue;
            }
            if (func_0012DA10(unit) && !func_0012DA9C(unit))
                indices[count++] = index;
        }
        indices[count] = -1;
        return func_0012DC0C(indices, 0);
    }
    return 0;
}
