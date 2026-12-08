#include "game/map_unit.h"

extern s32 D_801F0DE0;
extern s32 D_801F3658;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
s32 func_001914D0(void);
s32 D_801DADF0(void *u);
s32 func_001914D0(void);
void func_00191DE8(void) {
    MapUnit **u;
    if (func_001914D0() == 0) {
        D_801F0DE0 = 4;
        u = &g_map_unit_ptrs[D_801F3658];
        D_801F0FE1 = D_801DADF0(*u);
        D_801F0FDF = 2;
        D_801F0FE0 = 0;
    }
}
