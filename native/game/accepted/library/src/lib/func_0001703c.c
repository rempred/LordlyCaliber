#include "common/types.h"

s32 func_0001703c(s32 initial, s32 samples, s16 whole, u16 fraction)
{
    s32 steps = samples >> 3;
    s32 result;
    if (steps) {
        result = (s16)(initial + ((fraction * steps >> 16) + whole * steps));
    } else {
        result = (s16)initial;
    }
    return result;
}
