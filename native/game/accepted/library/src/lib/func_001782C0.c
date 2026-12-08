#include "game/scenario_177ed0.h"
#include "game/map_unit.h"

extern u8 D_8021E300[50], D_80218D90, D_80218D91, D_8018F53E, D_801F365D;
extern s8 D_801F3A34, D_801F0FE0;
extern s32 D_80218D94, D_801F0DE0, D_801F3658, D_801F0DE8;

void func_001782C0(void) {
    int i;
    if (D_80218D94 == 0) {
        for (i = 0; i < 50; ++i) {
            if (g_map_unit_ptrs[i]->flags & MAP_UNIT_FLAG_MOVING) {
                D_8021E300[i] = 1;
            } else {
                D_8021E300[i] = 0;
            }
            g_map_unit_ptrs[i]->flags &= ~MAP_UNIT_FLAG_MOVING;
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
        for (i = 0; i < 50; ++i) {
            if (D_8021E300[i]) {
                g_map_unit_ptrs[i]->flags |= MAP_UNIT_FLAG_MOVING;
            }
        }
        D_80218D94 = 0;
        D_801F3A34 = 0;
    }
}
