typedef unsigned char u8;
typedef unsigned int u32;
typedef signed int s32;

extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern void func_80093380(void *, u32);
#include "game/boot_mode_message_fields.h"
extern void func_000ae3f0(void);
extern s32 D_801977C8;

extern u8 cold_087200_icache_text_start[], cold_087200_icache_data_start[];
extern u8 cold_087200_dcache_data_start[], cold_087200_dcache_bss_start[];
extern u8 cold_087200_rom_start[], cold_087200_rom_end[], cold_087200_dma_text_start[];
extern u8 cold_087200_bss_start[], cold_087200_bss_end[];

void func_000515b0(void)
{
    os_inval_icache(cold_087200_icache_text_start,
        (u32)cold_087200_icache_data_start - (u32)cold_087200_icache_text_start);
    os_inval_dcache(cold_087200_dcache_data_start,
        (u32)cold_087200_dcache_bss_start - (u32)cold_087200_dcache_data_start);
    func_0002de50((u32)cold_087200_rom_start, cold_087200_dma_text_start,
        (u32)cold_087200_rom_end - (u32)cold_087200_rom_start);
    if (cold_087200_bss_start != cold_087200_bss_end) {
        func_80093380(cold_087200_bss_start,
            (u32)cold_087200_bss_end - (u32)cold_087200_bss_start);
    }
    func_80073164(0, 1, 1, 0x40, 1, 0x600, 0x2200);
    func_000ae3f0();
    D_801977C8 = 2;
}
