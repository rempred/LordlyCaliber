#include "game/stage_map_events.h"
#include "game/stage_map_overlay_load.h"

extern u8 overlay_a_icache_text_start[], overlay_a_icache_data_start[];
extern u8 overlay_a_dcache_data_start[], overlay_a_dcache_bss_start[];
extern u8 overlay_a_dma_text_start[], overlay_a_bss_start[], overlay_a_bss_end[];
extern u8 overlay_a_dma_rom_start[], overlay_a_dma_rom_end[];

extern s32 D_801F3658;

void func_0010CD0C(void)
{
    D_801F3658 = -1;
    func_800900C0(overlay_a_icache_text_start,
        (u32)overlay_a_icache_data_start - (u32)overlay_a_icache_text_start);
    func_80090010(overlay_a_dcache_data_start,
        (u32)overlay_a_dcache_bss_start - (u32)overlay_a_dcache_data_start);
    func_8009DA50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
        (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
    if (overlay_a_bss_start != overlay_a_bss_end) {
        func_80093380(overlay_a_bss_start,
            (u32)overlay_a_bss_end - (u32)overlay_a_bss_start);
    }
    func_802173B0(1);
}
