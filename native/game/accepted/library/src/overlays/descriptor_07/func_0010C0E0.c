#include "game/stage_map_overlay_load.h"

extern u8 ba0c_icache_start[], ba0c_icache_end[];
extern u8 ba0c_dcache_start[], ba0c_dcache_end[];
extern u8 ba0c_dma_destination[], ba0c_bss_start[], ba0c_bss_end[];
extern u8 D_0018F100[], D_00195410[];
extern s32 D_801F0DE0;
extern u8 D_801F365D;

void func_0010C0E0(void)
{
    func_800900C0(ba0c_icache_start,
        (u32)ba0c_icache_end - (u32)ba0c_icache_start);
    func_80090010(ba0c_dcache_start,
        (u32)ba0c_dcache_end - (u32)ba0c_dcache_start);
    func_8009DA50((u32)D_0018F100, ba0c_dma_destination,
        (u32)D_00195410 - (u32)D_0018F100);
    if (ba0c_bss_start != ba0c_bss_end) {
        func_80093380(ba0c_bss_start,
            (u32)ba0c_bss_end - (u32)ba0c_bss_start);
    }
    D_801F0DE0 = 0x17;
    D_801F365D |= 1;
}
