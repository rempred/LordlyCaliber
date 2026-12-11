#include "game/descriptor_15_tasks.h"

s16 func_001E0A38(void)
{
    s16 *value = D_801B94B8->interpolation.value;
    s16 target = D_801B94B8->interpolation.target;
    s32 frames = D_801B94B8->interpolation.frames;
    s16 difference;
    s16 step;

    if (value == 0) {
        return 0;
    }
    difference = target - *value;
    if (difference == 0) {
        return 1;
    }
    if (difference > 0) {
        step = target / frames;
    } else {
        step = -((255 - target) / frames);
    }
    *value += step;
    if (step < 0) {
        if (*value <= target) {
            *value = target;
            return 1;
        }
    } else if (*value >= target) {
        *value = target;
        return 1;
    }
    return 0;
}
