#include "game/scenario_loader_1a4c10.h"
#include "game/map_unit.h"

extern u8 D_801936A7;

s32 func_001A5968(void)
{
    s32 id = D_801936A7;
    s32 allowed = 1;
    if (!(g_map_unit_ptrs[0]->flags & 0x40) || ((id == 0x27) | (id == 0x33)) ||
        (((u32)(id - 0x2F) < 2) | (id == 0x3C)) || id == 0x3D)
        allowed = 0;
    return allowed;
}
