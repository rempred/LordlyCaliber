#include "common/types.h"

s32 rand(void);
extern const double D_800AE3F0, D_800AE3F8;

double rand_unit_double(void)
{
    u32 high = rand();
    u32 middle = rand();
    u32 bits = ((high << 18) & 0x0C000000) | (middle << 15) | (u32)rand();
    double value = (s32)bits;

    if ((s32)bits < 0) {
        value += D_800AE3F0;
    }
    return value * D_800AE3F8;
}
