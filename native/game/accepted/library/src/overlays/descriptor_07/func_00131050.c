#include "game/map_unit.h"

void D_801B2B78(void *unit);
void func_00131050(void) {
    s32 i;
    for (i = 0; i < 50; i++) {
        D_801B2B78(g_map_unit_ptrs[i]);
    }
}
