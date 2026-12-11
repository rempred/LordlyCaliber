#include "game/map_unit.h"
#include "game/unit_cleanup.h"

typedef float f32;
typedef struct RuntimeUnit RuntimeUnit;

#define UNIT_FIELD(type, offset) (*(type *)((u8 *)unit + (offset)))
extern s32 map_unit_find_nearest_reachable_target(RuntimeUnit *unit);
extern void func_001070F4(RuntimeUnit *unit);

void map_unit_acquire_pursuit_target(RuntimeUnit *unit)
{
    s32 prior_index = UNIT_FIELD(s32, 0x84);

    if (prior_index == -1 && UNIT_FIELD(s32 *, 0xA8) != 0) {
        s32 position = map_unit_find_nearest_reachable_target(unit);

        /* The original preserves the prior -1 value across the selector call. */
        if (position != prior_index) {
            MapUnit *target;

            UNIT_FIELD(s32, 0x84) = UNIT_FIELD(s32 *, 0xA8)[position];
            func_001072B8(unit);
            target = g_map_unit_ptrs[UNIT_FIELD(s32, 0x84)];
            UNIT_FIELD(f32, 0x4C) = target->pos[0];
            UNIT_FIELD(f32, 0x54) = target->pos[2];
            UNIT_FIELD(f32, 0x50) = target->pos[1];
            UNIT_FIELD(s32, 0x64) = target->map_cell;
            func_001070F4(unit);
        }
    }
}
