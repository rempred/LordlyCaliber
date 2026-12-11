#include "common/mus_synth.h"

extern AlGlobalsLike *D_800A9E54;
extern const double D_800AE600, D_800AE608;

s32 func_00018ed4(s32 time)
{
    float samples = (float)time * D_800A9E54->outputRate;
    return (s32)(float)(samples / D_800AE600 + D_800AE608) & ~15;
}
