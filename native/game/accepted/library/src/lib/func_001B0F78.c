#include "game/scenario_1a9290.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/runtime_unit_source.h"

extern u8 D_8021E1E9, D_8021E37E;
extern u16 D_8021E37C;
extern s32 D_801F3658, D_801F0DE0;
extern u8 D_801F0FE1, D_801F0FDF, D_801F0FE0;
extern u32 func_001A9290(s32 mode, s32 group, u16 *item, u8 *target);
extern void stage_squad_compact_items(void *record);
extern s32 func_001B0B0C(s32 group);

void func_001B0F78(void)
{
    if (D_8021E1E9 == 0) {
        if (func_001A9290(0, D_801F3658, &D_8021E37C, &D_8021E37E) == 0) {
            stage_squad_compact_items(&g_squad_records[D_801F3658]);
            if (D_8021E37C == 0) {
                MapUnit **unit_slot;
                D_801F0DE0 = 4;
                unit_slot = &g_map_unit_ptrs[D_801F3658];
                D_801F0FE1 = func_0012F530(*unit_slot);
                D_801F0FDF = 2;
                D_801F0FE0 = 2;
            } else {
                D_8021E1E9++;
            }
        }
    } else if (func_001B0B0C(D_801F3658)) {
        D_8021E1E9 = 0;
    }
}
