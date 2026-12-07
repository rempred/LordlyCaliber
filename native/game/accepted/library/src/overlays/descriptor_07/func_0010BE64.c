#include "game/stage_map_overlay_load.h"

extern u8 b6a4_icache_start[], b6a4_icache_end[];
extern u8 b6a4_dcache_start[], b6a4_dcache_end[];
extern u8 b6a4_dma_destination[], b6a4_bss_start[], b6a4_bss_end[];
extern u8 D_00188B60[], D_0018F100[];
extern s32 D_801F0DE0;
extern u8 D_801F365D;
extern u8 D_80210219;

void func_0010BE64(void)
{
    func_800900C0(b6a4_icache_start,
        (u32)b6a4_icache_end - (u32)b6a4_icache_start);
    func_80090010(b6a4_dcache_start,
        (u32)b6a4_dcache_end - (u32)b6a4_dcache_start);
    func_8009DA50((u32)D_00188B60, b6a4_dma_destination,
        (u32)D_0018F100 - (u32)D_00188B60);
    if (b6a4_bss_start != b6a4_bss_end) {
        func_80093380(b6a4_bss_start,
            (u32)b6a4_bss_end - (u32)b6a4_bss_start);
    }
    D_801F0DE0 = 0x14;
    D_801F365D |= 1;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
}
