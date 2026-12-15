/*
 * Handle Ovl08Marker state changes on the stage map.
 * Start effects, wait for completion flags and update the unit's
 * active bit, marker visibility or displayed class.
 */
#include "game/ovl08_effect_record.h"
#include "game/ovl08_marker.h"

void func_00147FA8(void);

void func_001497D0(Ovl08Marker *marker)
{
}

void func_001497D8(Ovl08Marker *marker)
{
    switch (marker->step) {
    case 0:
        marker->flags = (marker->flags & 0xFFEB) | 0x4008;
        func_0014A7D8(1, (s32)marker);
        marker->step = 1;
        break;
    case 1:
        if (!(marker->flags & 4)) {
            break;
        }
        marker->unit->flags &= ~MAP_UNIT_FLAG_ACTIVE;
        marker->step = 2;
        /* Fall through. */
    case 2:
        marker->animation.header.fields.flags &= 0xFE;
        break;
    }
}

void func_00149888(Ovl08Marker *marker)
{
    switch (marker->step) {
    case 0:
        marker->flags = (marker->flags & 0xFFDF) | 0x6000;
        func_0014A7D8(3, (s32)marker);
        func_00147FA8();
        marker->step = 1;
        break;
    case 1:
        if (marker->flags & 0x20) {
            marker->step = 2;
        }
        break;
    case 2:
        marker->unit->flags &= ~0x80000;
        func_00147FA8();
        marker->alpha = 0xFF;
        marker->state = 0;
        marker->flags &= 0x9FFF;
        break;
    }
}

void func_00149954(Ovl08Marker *marker)
{
    switch (marker->step) {
    case 0:
        marker->flags = (marker->flags & 0xFFBF) | 0x6000;
        func_0014A7D8(4, (s32)marker);
        marker->step = 1;
        break;
    case 1:
        if (!(marker->flags & 0x40)) {
            break;
        }
        marker->step = 2;
        /* Fall through. */
    case 2:
        marker->animation.header.fields.flags &= 0xFE;
        if (marker->unit->flags & 0x80000) {
            marker->state = 3;
            marker->step = 0;
        }
        break;
    }
}

void func_00149A10(Ovl08Marker *marker)
{
    s32 mode;
    if (marker->step == 0) {
        mode = 0;
        if (marker->unit->unit_kind == 1) {
            u32 follower = marker->unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER;
            mode = follower == 0;
        }
        marker->animation.header.fields.mode = mode;
        marker->animation.header.fields.class_id = func_001460B8(marker->unit, mode);
        marker->state = 0;
        marker->flags &= 0xFBFF;
    }
}
