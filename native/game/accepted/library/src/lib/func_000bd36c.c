#include "common/types.h"

s32 func_000bd36c(u16 current, u16 maximum)
{
    s32 remaining;
    s32 limit;

    if (current == maximum) {
        return 0;
    }
    limit = maximum;
    if (current == 0) {
        return 11;
    }
    remaining = limit / 10U;
    remaining = 9 - current / (u32)(u16)remaining;
    return remaining < 0 ? 0 : remaining + 1;
}
