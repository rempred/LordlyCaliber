#include "common/types.h"

extern const double D_800AE578, D_800AE580, D_800AE588;

s16 func_00016efc(double volume, double target, s32 count, u16 *fraction)
{
    double rate, delta, remainder;
    s16 whole;
    s32 carry;

    if (count == 0) {
        if (volume <= target) {
            *fraction = 0xFFFF;
            return 0x7FFF;
        }
        *fraction = 0;
        return -0x8000;
    }
    rate = D_800AE578 / count;
    if (target < D_800AE578) {
        target = D_800AE578;
    }
    if (volume <= 0.0) {
        volume = D_800AE578;
    }
    delta = (target - volume) * rate * D_800AE580;
    whole = (s16)delta;
    remainder = (delta - whole) + D_800AE578;
    carry = (s32)remainder;
    whole = whole + (carry - 1);
    *fraction = (u32)((remainder - (s16)carry) * D_800AE588);
    return whole;
}
