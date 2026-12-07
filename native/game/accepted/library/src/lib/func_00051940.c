typedef unsigned char u8;
typedef unsigned int u32;
typedef signed int s32;

extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern void func_80093380(void *, u32);
#include "game/boot_mode_message_fields.h"
extern s32 func_0007413c(void);
extern unsigned short D_800C4C26;

extern u8 cold_071280_icache_text_start[], cold_071280_icache_data_start[];
extern u8 cold_071280_dcache_data_start[], cold_071280_dcache_bss_start[];
extern u8 cold_071280_rom_start[], cold_071280_rom_end[], cold_071280_dma_text_start[];
extern u8 cold_071280_bss_start[], cold_071280_bss_end[];

void func_00051940(void)
{
    os_inval_icache(cold_071280_icache_text_start,
        (u32)cold_071280_icache_data_start - (u32)cold_071280_icache_text_start);
    os_inval_dcache(cold_071280_dcache_data_start,
        (u32)cold_071280_dcache_bss_start - (u32)cold_071280_dcache_data_start);
    func_0002de50((u32)cold_071280_rom_start, cold_071280_dma_text_start,
        (u32)cold_071280_rom_end - (u32)cold_071280_rom_start);
    if (cold_071280_bss_start != cold_071280_bss_end) {
        func_80093380(cold_071280_bss_start,
            (u32)cold_071280_bss_end - (u32)cold_071280_bss_start);
    }
    func_80073164(0, 8, 2, 0x40, 0x40, 0x100, 0x3000);
    if (func_0007413c()) {
        D_800C4C26 = 9;
    }
}
