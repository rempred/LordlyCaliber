#include "game/map_unit.h"
extern u8 D_801969C0[];
extern u8 D_80214EB8;
extern s32 D_801F0E04;
extern s32 D_801F0DE0;
extern s32 D_801F3658;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
s32 func_0012F530(void *);
void func_00120280(void) {
    MapUnit **u;
    D_801969C0[D_801F0E04 * 11] = D_80214EB8 + 1;
    D_801F0DE0 = 4;
    u = &g_map_unit_ptrs[D_801F3658];
    D_801F0FE1 = func_0012F530(*u);
    D_801F0FDF = 3;
    D_801F0FE0 = 0;
}
