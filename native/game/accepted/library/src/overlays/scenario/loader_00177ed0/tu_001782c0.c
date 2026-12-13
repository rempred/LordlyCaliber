#include "game/map_unit.h"
#include "game/scenario_177ed0.h"

u8 D_8021E300[50];

extern u8 D_80218D90;
extern u8 D_80218D91;
extern u8 D_8018F53E;
extern u8 D_801F365D;
extern s8 D_801F3A34;
extern s8 D_801F0FE0;
extern s32 D_80218D94;
extern s32 D_801F0DE0;
extern s32 D_801F3658;
extern s32 D_801F0DE8;

void func_001782C0(void) {
    const int unit_count = sizeof(D_8021E300) / sizeof(D_8021E300[0]);
    int unit_index;

    if (D_80218D94 == 0) {
        for (unit_index = 0; unit_index < unit_count; ++unit_index) {
            if (g_map_unit_ptrs[unit_index]->flags & MAP_UNIT_FLAG_MOVING) {
                D_8021E300[unit_index] = 1;
            } else {
                D_8021E300[unit_index] = 0;
            }
            g_map_unit_ptrs[unit_index]->flags &= ~MAP_UNIT_FLAG_MOVING;
        }
        D_80218D94 = 1;
        D_801F3A34 = 1;
    }
    func_0017B984();
    if (D_80218D91) {
        func_00178450();
    }
    if (D_80218D90 == 5) {
        D_801F0DE0 = 3;
        D_801F3658 = -1;
        D_801F0DE8 = 0;
        D_801F0FE0 = 3;
        D_8018F53E = 0;
        D_801F365D |= 1;
        for (unit_index = 0; unit_index < unit_count; ++unit_index) {
            if (D_8021E300[unit_index]) {
                g_map_unit_ptrs[unit_index]->flags |= MAP_UNIT_FLAG_MOVING;
            }
        }
        D_80218D94 = 0;
        D_801F3A34 = 0;
    }
}

void func_0017841C(void) {
    if (D_80218D91) {
        D_80215AF4();
    }
}
