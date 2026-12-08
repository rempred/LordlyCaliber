#include "game/map_unit.h"

typedef struct {
    u32 flags;
    u8 unk04[0x6C];
    s32 unk70;
} Ovl08UnitArg;

s32 func_001461D4(Ovl08UnitArg *u) {
    s32 n = g_map_unit_active_count;
    s32 i;
    for (i = 0; i < n; i++) {
        if (g_map_unit_ptrs[i] == (MapUnit *)u) {
            return i;
        }
    }
    for (;;) {
    }
}
