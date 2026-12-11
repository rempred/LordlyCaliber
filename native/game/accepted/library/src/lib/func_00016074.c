#include "common/types.h"

extern u32 D_800B1A8C;
extern s32 D_800A9BA0, D_800B1A80, D_800B1A84, D_800B1A88;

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
