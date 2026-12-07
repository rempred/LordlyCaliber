#include "game/cold_boot_loader_79730.h"
#include "game/boot_mode_message_fields.h"

extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern void func_80093380(void *, u32);
extern s32 D_801977C8;

extern u8 cold_079730_icache_text_start[], cold_079730_icache_data_start[];
extern u8 cold_079730_dcache_data_start[], cold_079730_dcache_bss_start[];
extern u8 cold_079730_rom_start[], cold_079730_rom_end[], cold_079730_dma_text_start[];
extern u8 cold_079730_bss_start[], cold_079730_bss_end[];

void func_000514ec(void)
{
    os_inval_icache(cold_079730_icache_text_start,
        (u32)cold_079730_icache_data_start - (u32)cold_079730_icache_text_start);
    os_inval_dcache(cold_079730_dcache_data_start,
        (u32)cold_079730_dcache_bss_start - (u32)cold_079730_dcache_data_start);
    func_0002de50((u32)cold_079730_rom_start, cold_079730_dma_text_start,
        (u32)cold_079730_rom_end - (u32)cold_079730_rom_start);
    if (cold_079730_bss_start != cold_079730_bss_end) {
        func_80093380(cold_079730_bss_start,
            (u32)cold_079730_bss_end - (u32)cold_079730_bss_start);
    }
    func_80073164(0, 8, 2, 0x40, 0x40, 0x100, 0x1800);
    func_00079730();
    D_801977C8 = 1;
}
