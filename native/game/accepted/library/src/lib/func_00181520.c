#include "game/scenario_17f9c0.h"

s32 func_00181520(void) {
    s16 *p = D_8021AF00->alphaPtr;
    s16 target = D_8021AF00->unk10;
    s32 frames = D_8021AF00->unk14;
    s16 d;
    s16 step;
    if (p == ((void *)0)) {
        return 0;
    }
    d = target - *p;
    if (d == 0) {
        return 1;
    }
    if (d > 0) {
        step = target / frames;
    } else {
        step = -((255 - target) / frames);
    }
    *p += step;
    if (step < 0) {
        if (*p <= target) {
            *p = target;
            return 1;
        }
    } else if (*p >= target) {
        *p = target;
        return 1;
    }
    return 0;
}
