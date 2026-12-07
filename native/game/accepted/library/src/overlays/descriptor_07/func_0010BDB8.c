#include "game/scenario_loader_1a4c10.h"
#include "game/stage_map_overlay_load.h"

extern u8 bc4c_icache_start[], bc4c_icache_end[];
extern u8 bc4c_dcache_start[], bc4c_dcache_end[];
extern u8 bc4c_dma_destination[], bc4c_bss_start[], bc4c_bss_end[];
extern u8 D_001A4C10[], D_001A9290[];
extern s32 D_801F0DE0;
extern u8 D_801F365D;

void func_0010BDB8(void)
{
    D_801F0DE0 = 0x19;
    func_800900C0(bc4c_icache_start,
        (u32)bc4c_icache_end - (u32)bc4c_icache_start);
    func_80090010(bc4c_dcache_start,
        (u32)bc4c_dcache_end - (u32)bc4c_dcache_start);
    func_8009DA50((u32)D_001A4C10, bc4c_dma_destination,
        (u32)D_001A9290 - (u32)D_001A4C10);
    if (bc4c_bss_start != bc4c_bss_end) {
        func_80093380(bc4c_bss_start,
            (u32)bc4c_bss_end - (u32)bc4c_bss_start);
    }
    func_001A59F0();
    D_801F365D |= 1;
}
