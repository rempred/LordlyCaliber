#include "common/types.h"

extern void (*D_800A9894)(s16 command, s32 value);
u32 osSetIntMask(u32 mask);

void func_00011440(void (*callback)(s16, s32))
{
    u32 mask = osSetIntMask(1);
    D_800A9894 = callback;
    osSetIntMask(mask);
}
