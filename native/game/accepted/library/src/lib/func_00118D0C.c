#include "game/map_unit.h"
#include "game/unit_cleanup.h"

typedef struct RuntimeUnit RuntimeUnit;
#define FIELD(object, type, offset) (*(type *)((u8 *)(object) + (offset)))
extern s8 D_801F1039[];
extern u16 D_801F1042[];
extern u8 D_801F1052[];

void func_00118D0C(RuntimeUnit *unit)
{
    s32 first = 0;
    s32 index;
    /* Selecting both bounds retains the observed register loop limit. */
    s32 limit;
    if (FIELD(unit, u32, 0x00) & 8) {
        first = 30;
        limit = 50;
    } else {
        limit = 50;
    }

    for (index = first; index < limit; index++) {
        MapUnit *other = g_map_unit_ptrs[index];
        if (first != 0) {
            if (other->flags & MAP_UNIT_FLAG_PLAYER)
                continue;
        } else if (!(other->flags & MAP_UNIT_FLAG_PLAYER)) {
            continue;
        }
        if (FIELD(other, s32, 0x84) == FIELD(unit, u8, 0x04)) {
            FIELD(other, s32, 0x84) = -1;
            func_001072B8(other);
        }
    }

    /* The signed entry comparison preserves the observed -1 sentinel. */
    for (index = 0; index < 8; index++) {
        if (D_801F1039[index] == FIELD(unit, u8, 0x04))
            break;
    }
    if (index != 8) {
        D_801F1039[index] = -1;
        D_801F1042[index] = 0xFFFF;
        D_801F1052[index] = 0;
    }
}
