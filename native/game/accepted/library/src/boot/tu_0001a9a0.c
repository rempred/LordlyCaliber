#include "common/types.h"

extern u32 D_800C4B30;

u32 osSetIntMask(u32 mask);

void func_0001a9a0(void)
{
    u32 mask = osSetIntMask(1);
    D_800C4B30 = 1;
    osSetIntMask(mask);
}

void func_0001a9d0(void)
{
    u32 mask = osSetIntMask(1);
    D_800C4B30 = 0;
    osSetIntMask(mask);
}
