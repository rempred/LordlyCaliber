#include "game/army_org.h"

typedef struct {
    s32 n;
    s32 unk4;
    s32 x;
    s32 y;
} Bob87;
typedef struct {
    u8 unk0000[0x12C];
    u16 h12C;
    u8 unk012E[0xF76];
    Bob87 bob[8];
} Menu87;
extern s16 D_801EF1BE[];

void func_000b46ac(s32 x, s32 y) {
    Menu87 *m = (Menu87 *)g_army_org_workspace;
    s32 v = D_801EF1BE[m->h12C % 10];
    m->bob[0].x = x;
    m->bob[0].y = y + v;
}
