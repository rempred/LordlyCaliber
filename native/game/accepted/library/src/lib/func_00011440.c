#include "common/types.h"

extern void (*D_800A9894)(s16 command, s32 value);
unsigned int cpu_set_int_mask(unsigned int mask);

void func_00011440(void (*callback)(s16, s32))
{
    u32 mask = cpu_set_int_mask(1);
    D_800A9894 = callback;
    cpu_set_int_mask(mask);
}
