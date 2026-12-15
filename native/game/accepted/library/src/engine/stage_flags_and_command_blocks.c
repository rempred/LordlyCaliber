/*
 * Read and update stage flags in D_80197168 for story and map code.
 * func_0005c140 checks the separate command block bits in D_80197AE7.
 */
#include "common/types.h"

extern s32 D_80196F58;
extern u8 D_80197168[];
extern u8 D_80197AE7[];

u8 D_801951A1;

void bzero(void *destination, s32 size);

void func_0005c060(void) {
    D_80197168[0] |= 1;
}

void func_0005c078(void) {
    D_80197168[0] &= ~1;
}

void func_0005c090(s32 flag, s32 value) {
    if (value) {
        D_80197168[flag / 8] |= 1 << (flag % 8);
    } else {
        D_80197168[flag / 8] &= ~(1 << (flag % 8));
    }
}

s32 func_0005c110(s32 flag)
{
    return (D_80197168[flag / 8] >> (flag % 8)) & 1;
}

s32 func_0005c140(s32 flag) {
    if (flag == -1) {
        return 1;
    }
    return ((D_80197AE7[flag / 8] >> (flag % 8)) & 1) ^ 1;
}

void func_0005c184(int value)
{
    D_80196F58 = value;
}

void func_0005c190(void) {
    D_801951A1 |= 1;
}

void func_0005c1a8(void) {
    bzero(D_80197AE7, 8);
}
