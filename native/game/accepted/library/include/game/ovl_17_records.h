#ifndef OB64_GAME_OVL_17_RECORDS_H
#define OB64_GAME_OVL_17_RECORDS_H

#include "common/types.h"

typedef struct {
    u8 b[0x40];
} Rec699;

typedef struct {
    u8 member;
    u8 position;
} MemberPlacement;

void func_0006ce7c(void);
void func_0006d3d0(void);
void func_0006d634(u8 *source, s32 count);
void func_0006d7d8(MemberPlacement (*placements)[5], s32 count);
Rec699 *func_0006cae0(Rec699 *matrix);
void func_0006d96c(void);
void func_0006dcc4(void);
void func_0006df34(void);

#endif
