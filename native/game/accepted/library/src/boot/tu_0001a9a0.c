#include "common/types.h"

extern u32 D_800C4B30;

unsigned int cpu_set_int_mask(unsigned int mask);

void func_0001a9a0(void)
{
    u32 mask = cpu_set_int_mask(1);
    D_800C4B30 = 1;
    cpu_set_int_mask(mask);
}

void func_0001a9d0(void)
{
    u32 mask = cpu_set_int_mask(1);
    D_800C4B30 = 0;
    cpu_set_int_mask(mask);
}
