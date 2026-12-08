#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"
extern s32 D_801F3658, D_801F1074, D_801F0DE0;
extern s8 D_801F1039[], D_801F365C;
extern u8 D_801969BA[][11], D_801969C1[][11];
extern u8 D_801F3680, D_801F3674, D_801F0FE0;
extern s16 D_801F36D0;
extern int func_0012E950(int);
extern void func_0015DF10(unsigned int);
extern u8 b040_icache_start[], b040_icache_end[], b040_dcache_start[], b040_dcache_end[];
extern u8 b040_dma_destination[], b040_bss_start[], b040_bss_end[], D_00165FC0[], D_00171EA0[];
extern void func_800900C0(void *, s32);
extern void func_80090010(void *, s32);
extern void func_8009DA50(u32, u8 *, u32);
extern void func_80093380(void *, s32);

void func_0010CAB4(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    s32 i;
    unit->flags &= ~0x400000;
    if (unit->flags & 0x40) {
        D_801F1074 = D_801F3658;
        D_801F3658 = func_0012E950(D_801969BA[func_0012E968(unit)][0]);
        unit = g_map_unit_ptrs[D_801F3658];
        if (D_801969C1[func_0012E968(unit)][0] == 7) {
            D_801F0DE0 = 9;
            D_801F3680 = 10;
            D_801F36D0 = 120;
            func_0015DF10(9);
            D_801F3674 = 1;
            return;
        }
    }
    for (i = 0; i < 8; i++)
        if (D_801F1039[i] == unit->squad_index)
            break;
    if (i != 8) {
        D_801F0DE0 = 9;
        D_801F36D0 = 45;
        D_801F3680 = 9;
        func_0015DF10(9);
        D_801F3674 = 1;
        D_801F0FE0 = 1;
        return;
    }

    func_800900C0(b040_icache_start, b040_icache_end - b040_icache_start);
    func_80090010(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_8009DA50((u32)D_00165FC0, b040_dma_destination, (u32)D_00171EA0 - (u32)D_00165FC0);
    if (b040_bss_start != b040_bss_end)
        func_80093380(b040_bss_start, b040_bss_end - b040_bss_start);
    /* Preserve the mode write before the floating-point direction calculation. */
    do {
        D_801F0DE0 = 5;
    } while (0);
    D_801F365C = (s8)(s32)(unit->target_angle * 8.0f + 0.5f) % 8;
}
