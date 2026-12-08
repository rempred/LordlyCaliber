#include "game/map_unit.h"

extern s32 D_801F0DE0;
extern s32 D_801F0DE8;
extern u8 D_801F365D;
void D_801D25E4(void *unit);
void func_001208C0(void) {
    s32 i;
    s32 any;
    i = 0;
    any = 0;
    for (; i < g_map_unit_active_count; i++) {
        MapUnit *u = g_map_unit_ptrs[i];
        if (u->flags & MAP_UNIT_FLAG_NO_DORMANT) {
            D_801D25E4(u);
            u->flags |= MAP_UNIT_FLAG_MOVING;
            if (u->flags & MAP_UNIT_FLAG_NO_DORMANT) {
                any = 1;
            }
        }
    }
    if (!any) {
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_801F365D &= 0xFE;
    }
}
