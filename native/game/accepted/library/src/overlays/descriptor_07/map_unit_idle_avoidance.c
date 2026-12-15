/*
 * Idle mode 2 on the stage map. The MapUnit flag 0x2000 marks a temporary response.
 * With no waypoints the unit steers locally. One waypoint sends it back to the saved
 * origin. Heading selection and the step probes live in
 * map_unit_avoidance_and_idle_pursuit.c.
 *
 * To change how long steering lasts, review both 0x5A writes at entry, the reload on
 * expiry and the return trip checks in func_00105CC0. The heading refresh counter in
 * func_001289BC is shared across units and separate from this timer.
 */

#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_cleanup.h"

typedef float f32;

typedef struct RuntimeUnit RuntimeUnit;

extern f32 func_00128050(RuntimeUnit *unit);
extern void func_001289BC(RuntimeUnit *unit);

#define MAP_UNIT(unit) ((MapUnit *)(unit))


/* === Saving the idle position === */

/*
 * Start avoidance only if func_00128050 finds a heading for unit. Save the current
 * point and cell in waypoint zero, with the route mode at +0x98 and facing at +0x9C for
 * restoration after the return.
 */
void map_unit_try_start_idle_avoidance(RuntimeUnit *unit)
{
    /* Test for a heading now. The steering update samples it again. */
    if (func_00128050(unit) != -1.0f) {
        u32 flags = MAP_UNIT(unit)->flags;
        f32 x = MAP_UNIT(unit)->pos[0];
        f32 y = MAP_UNIT(unit)->pos[1];
        f32 z = MAP_UNIT(unit)->pos[2];
        s32 cell = MAP_UNIT(unit)->map_cell;
        u8 field91 = MAP_UNIT(unit)->bytes_90[1];
        f32 angle = MAP_UNIT(unit)->angle;

        /* Both +0x88 stores occur in retail, around the +0x20 byte clear. */
        MAP_UNIT(unit)->words_7c[3] = 0x5A;
        MAP_UNIT(unit)->field_20 = 0;
        MAP_UNIT(unit)->words_7c[3] = 0x5A;
        /* Store the return point now but leave the count at zero during steering. */
        MAP_UNIT(unit)->flags = flags | 0x2000;
        MAP_UNIT(unit)->waypoint_pos[0] = x;
        MAP_UNIT(unit)->waypoint_pos[1] = y;
        MAP_UNIT(unit)->waypoint_pos[2] = z;
        MAP_UNIT(unit)->words_58[0] = cell;
        MAP_UNIT(unit)->byte_98 = field91;
        MAP_UNIT(unit)->float_9c = angle;
    }
}

/* === Steering and returning === */

/*
 * While unit's signed counter is positive, steer once and subtract one. A call starting
 * at zero or below only rechecks the heading. If one is available the next call resumes
 * steering with 90 remaining.
 */
void map_unit_update_idle_avoidance(RuntimeUnit *unit)
{
    if ((s32)MAP_UNIT(unit)->words_7c[3] > 0) {
        func_001289BC(unit);
        MAP_UNIT(unit)->words_7c[3]--;
    } else {
        MAP_UNIT(unit)->words_7c[3] = 0x5A;
        if (func_00128050(unit) == -1.0f) {
            u32 flags;

            /*
             * No heading remains. Path cleanup also clears +0x88, overwriting the
             * reload above.
             */
            func_001072B8(unit);
            flags = MAP_UNIT(unit)->flags;
            /*
             * Activate the saved point with count and cursor both 1. Leave 0x2000 set
             * so func_00105CC0 follows the return route. On the way back, a valid
             * heading can shorten the countdown by two extra steps or restart avoidance
             * at expiry.
             */
            MAP_UNIT(unit)->field_20 = 1;
            MAP_UNIT(unit)->word_24 = 1;
            /* Clear the explicit tracking bits before returning to the saved cell. */
            flags &= ~4;
            flags &= ~0x200;
            MAP_UNIT(unit)->flags = flags;
        }
    }
}

/* Empty entry point with no state changes. */
void func_00128E78(void)
{
}
