#include "game/map_unit.h"
extern s32 D_801F3658;
extern s32 D_801F1074;
extern u8 D_80214A60;
extern u8 D_80214A62;
extern u8 D_80214A63;
extern u8 D_801F365D;
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
void D_801B2D2C(void *u);
void D_801C8EAC(s32 a);
u8 D_801DADF0(void *u);
void func_0016FA90(void) {
    s32 cur = D_801F3658;
    MapUnit *u = g_map_unit_ptrs[cur];
    s32 sel;
    if ((u8)(D_80214A60 - 1) < 2) {
        if (D_80214A60 == 1) {
            sel = D_801F1074;
            D_801B2D2C(u);
            D_801C8EAC(1);
            *(u32 *)u &= ~2;
            D_801F3658 = cur;
            D_801F1074 = sel;
            D_801F365D |= 1;
            u->bytes_90[1] = D_80214A62;
            u->bytes_90[2] = D_80214A63;
        }
        D_801F0DE0 = 4;
        D_801F0FE1 = D_801DADF0(u);
        D_801F0FDF = 1;
        D_801F0FE0 = 2;
    }
}
