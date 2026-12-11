#include "common/types.h"

s32 rand(void);
extern const double D_800AE3C0;

float rand_float_unit(void)
{
    u32 high = rand();
    u32 middle = rand();
    u32 bits = ((high << 18) & 0x0C000000) | (middle << 15) | (u32)rand();
    double value = (s32)bits;

    if ((s32)bits < 0) {
        value += D_800AE3C0;
    }
    return (float)value * 2.3283064365386962890625e-10f;
}
