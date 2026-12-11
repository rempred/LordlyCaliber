#include "common/types.h"

extern u8 *D_801B989C;

s32 func_001EB4D8(void)
{
    s16 *current = *(s16 **)D_801B989C;
    s16 target = *(s16 *)(D_801B989C + 4);
    s16 step = *(s16 *)(D_801B989C + 6);
    s16 delta;
    s16 distance = target - *current;
    if (distance == 0) {
        return 1;
    }
    if (distance > 0) {
        delta = target / step;
    } else {
        delta = -((0xFF - target) / step);
    }
    *current += delta;
    if (delta < 0) {
        if (*current <= target) {
            *current = target;
            return 1;
        }
    } else if (*current >= target) {
        *current = target;
        return 1;
    }
    return 0;
}
