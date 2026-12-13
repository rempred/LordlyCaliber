#include "common/types.h"

extern s32 D_800A9BA0, D_800B1A80, D_800B1A84, D_800B1A88;
extern u32 D_800B1A8C;

u32 func_00015fd0(u32 retrace, u32 output_rate, u32 vsyncs_per_second, u32 extra_ratio)
{
    u32 samples = (retrace * output_rate + vsyncs_per_second - 1U) / vsyncs_per_second;
    u32 frame = (samples / 184U + 1) * 184U;
    u32 margin;
    D_800B1A80 = frame;
    D_800B1A84 = D_800B1A80 - 184U;
    D_800B1A88 = frame + 184U;
    margin = frame * extra_ratio / 100U;
    D_800B1A8C = margin;
    margin += 184U;
    return frame + margin;
}

s32 func_00016074(u32 position)
{
    if (D_800B1A8C + 184 < position) {
        if (D_800A9BA0) {
            D_800A9BA0 = 0;
            return D_800B1A84;
        }
    } else if (position < D_800B1A8C) {
        if (D_800A9BA0) {
            D_800A9BA0 = 0;
            return D_800B1A88;
        }
    } else {
        D_800A9BA0 = 1;
    }
    return D_800B1A80;
}
