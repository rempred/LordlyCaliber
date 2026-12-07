#ifndef OB64_GAME_LOADER_2447A0_PATH_H
#define OB64_GAME_LOADER_2447A0_PATH_H
#include "common/types.h"

typedef struct {
    s32 count, duration;
    float *distance, *x, *y, *cx, *cy;
} Loader244Path;

typedef struct {
    Loader244Path *path;
    s16 step;
} Loader244Playback;

typedef struct { s16 x, y, duration; } Loader244Knot;
void func_002449B0(Loader244Path *path, Loader244Knot *points);

static inline float sample(float position, float *knots, float *values, float *coefficients, s32 count) {
    s32 lo = 0;
    s32 hi = count - 1;
    s32 mid;
    float interval;
    float leftCoefficient;
    float rightCoefficient;
    float offset;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (knots[mid] < position) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    lo -= lo > 0;
    offset = position - knots[lo];
    rightCoefficient = coefficients[lo + 1];
    leftCoefficient = coefficients[lo];
    interval = knots[lo + 1] - knots[lo];
    return (((rightCoefficient - leftCoefficient) * offset / interval + leftCoefficient * 3.0f) * offset + ((values[lo + 1] - values[lo]) / interval - (leftCoefficient + leftCoefficient + rightCoefficient) * interval)) * offset + values[lo];
}


#endif
