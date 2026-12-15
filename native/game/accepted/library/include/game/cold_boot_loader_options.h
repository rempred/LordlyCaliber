#ifndef OB64_GAME_COLD_BOOT_LOADER_OPTIONS_H
#define OB64_GAME_COLD_BOOT_LOADER_OPTIONS_H

#include "common/types.h"

typedef struct {
    u8 enabled, pad01[3];
    void *text;
    u8 value;
    u8 saved;
    u8 first, last, flags, pad0D[3];
} LoaderOption;
extern LoaderOption D_801A76B8[14];
extern struct {
    u16 h0;
    u16 h2;
    u8 b4;
    u8 b5;
    u8 b6;
    u8 b7;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 bD;
    u8 bE;
} D_800E9C0A;
void func_0003FE5C(s32 value);

#endif
