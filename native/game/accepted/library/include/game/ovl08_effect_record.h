#ifndef OB64_OVL08_EFFECT_RECORD_H
#define OB64_OVL08_EFFECT_RECORD_H
#include "common/types.h"

typedef struct {
    u8 next;
    u8 kind;
    u8 state;
    u8 unk03;
    s32 key;
    u8 data[0x84];
} Rec149;

Rec149 *func_0014A7D8(u8 kind, s32 key);
Rec149 *D_801F95F8(u8 kind, s32 key);
extern void (*D_801FD1E4[])(Rec149 *entry);
void func_00149DB0(Rec149 *entry);
void func_00149A80(Rec149 *entry);
void func_0014A0E4(Rec149 *entry);
void func_0014A368(Rec149 *entry);
void func_0014A5EC(Rec149 *entry);
#endif
