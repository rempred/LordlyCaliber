#include "game/scenario_loader_171ea0.h"
#include "common/types.h"
#include "game/map_unit.h"

extern u8 D_8018F550, D_8018F551, D_8018F552;
extern u8 D_8021AFD8, D_8021AFD9, D_8021AFDA;
extern s8 D_8021AFE4, D_8021AFE5, D_8021AFE6;
extern u8 D_8021AFE7, D_8021AFE9, D_8021AFEA, D_8021AFEB;
extern s32 D_8018F548, D_8018F54C, D_8021AFD0, D_8021AFD4;
extern s32 D_8021AFDC, D_8021AFE0;
extern s32 D_801F0DE0, D_801F0DE8, D_80214F64, D_8021AFC0;
extern void *D_8021AFC8, *D_8021AFCC;
#include "game/boot_command_stream.h"

#define COLOR_STEP(step, target, current, frames) { \
    s8 to = *(s8 *)&(target); \
    s8 from = *(s8 *)&(current); \
    (step) = (to - from) / (frames); \
    if ((u8)to != (u8)from && !(step)) { \
        if ((u8)from < (u8)to) (step) = 1; \
        else (step) = -1; \
    } \
}

void func_001742D0(int mode)
{
    s32 index;
    D_801F0DE0 = 26;
    D_801F0DE8 = -1;
    D_8021AFC8 = boot_command_stream_dispatch(0x0218e9b4, 25, -3, 1);
    D_8021AFCC = boot_command_stream_dispatch(0x0218e9b4, 25, -3, 4);
    D_8021AFE7 = 0;
    D_8021AFD0 = D_8018F548;
    D_8021AFD4 = D_8018F54C;
    D_8021AFD8 = D_8018F550;
    D_8021AFD9 = D_8018F551;
    D_8021AFDA = D_8018F552;
    D_8021AFDC = 0;
    D_8021AFE0 = 0;
    COLOR_STEP(D_8021AFE4, D_8021AFD8, D_8018F550, 40);
    COLOR_STEP(D_8021AFE5, D_8021AFD9, D_8018F551, 30);
    COLOR_STEP(D_8021AFE6, D_8021AFDA, D_8018F552, 30);
    func_00175B48();
    D_8021AFC0 = 2;
    D_80214F64 = 0;
    D_8021AFE9 = 0;
    D_8021AFEA = 1;
    D_8021AFEB = mode;
    /* One count load supplies the entry check and the entire unit scan. */
    for (index = 0; index < *(const s32 *)&g_map_unit_active_count; ++index) {
        MapUnit *unit = g_map_unit_ptrs[index];
        if (unit->flags & MAP_UNIT_FLAG_MOVING) {
            unit->flags &= ~MAP_UNIT_FLAG_MOVING;
        }
    }
}
