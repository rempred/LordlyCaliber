#include "common/types.h"

extern u8 D_80196A81[];

void func_0007d90c(u8 number, u8 value)
{
    s32 index = number - 1;
    s32 bits = D_80196A81[index / 8];
    s32 shift = index & 7;
    s32 cleared = bits & ~(1 << shift);

    D_80196A81[index / 8] = cleared | (value << shift);
}
