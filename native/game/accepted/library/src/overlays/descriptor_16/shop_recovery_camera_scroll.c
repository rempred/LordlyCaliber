/*
 * Step the recovery scene camera toward the Ovl16Scroll targets.
 * Return the number of axes that have snapped to their targets.
 */
#include "game/ovl16_task.h"

typedef struct {
    s32 field00;
    float x, y;
} CameraPosition;

extern CameraPosition D_801D0770;
extern float D_801D0774, D_801D0778;
extern const double D_8022D0B0, D_8022D0B8;

#define ADVANCE_AXIS(axis, target, distance, minimum) { \
    float step; \
    if (scroll->mode) { \
        step = 0.7f; \
    } else { \
        step = (distance) < 0 ? -(distance) : (distance); \
        step /= 7.0f; \
        if (step < minimum) step = 0.5f; \
    } \
    if ((distance) >= step) { \
        position->axis += step; \
    } else if ((distance) <= -step) { \
        position->axis -= step; \
    } else { \
        position->axis = scroll->target; \
        reached++; \
    } \
}

s32 func_002804E0(Ovl16Scroll *scroll)
{
    CameraPosition *position = &D_801D0770;
    s16 dx = scroll->targetX - D_801D0774;
    s16 dy = scroll->targetY - D_801D0778;
    s16 reached = 0;
    ADVANCE_AXIS(x, targetX, dx, D_8022D0B0);
    ADVANCE_AXIS(y, targetY, dy, D_8022D0B8);
    return reached;
}
