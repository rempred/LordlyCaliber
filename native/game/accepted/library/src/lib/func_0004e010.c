typedef unsigned char u8;
typedef unsigned int u32;
typedef signed int s32;
extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern void func_80093380(void *, s32);
extern void func_801D0840(void);
extern void func_0027B2EC(void);
#include "game/boot_mode_message_fields.h"
extern void func_8007337C(void);
extern void func_0020BCE0(void);

/* Keep independently referenced linker boundaries distinct, including aliases
 * at the same runtime address, as in the original loader sequence. */
extern u8 cold_213b10_icache_text_start[], cold_213b10_icache_data_start[];
extern u8 cold_213b10_dcache_data_start[], cold_213b10_dcache_bss_start[];
extern u8 cold_213b10_rom_start[], cold_213b10_rom_end[], cold_213b10_dma_text_start[];
extern u8 cold_213b10_bss_start[], cold_213b10_bss_end[];
extern u8 cold_22a280_icache_text_start[], cold_22a280_icache_data_start[];
extern u8 cold_22a280_dcache_data_start[], cold_22a280_dcache_bss_start[];
extern u8 cold_22a280_rom_start[], cold_22a280_rom_end[], cold_22a280_dma_text_start[];
extern u8 cold_22a280_bss_start[], cold_22a280_bss_end[];

void func_0004e010(void)
{
    os_inval_icache(cold_213b10_icache_text_start, cold_213b10_icache_data_start - cold_213b10_icache_text_start);
    os_inval_dcache(cold_213b10_dcache_data_start, cold_213b10_dcache_bss_start - cold_213b10_dcache_data_start);
    func_0002de50((u32)cold_213b10_rom_start, cold_213b10_dma_text_start,
        (u32)cold_213b10_rom_end - (u32)cold_213b10_rom_start);
    if (cold_213b10_bss_start != cold_213b10_bss_end) {
        func_80093380(cold_213b10_bss_start, cold_213b10_bss_end - cold_213b10_bss_start);
    }
    os_inval_icache(cold_22a280_icache_text_start, cold_22a280_icache_data_start - cold_22a280_icache_text_start);
    os_inval_dcache(cold_22a280_dcache_data_start, cold_22a280_dcache_bss_start - cold_22a280_dcache_data_start);
    func_0002de50((u32)cold_22a280_rom_start, cold_22a280_dma_text_start,
        (u32)cold_22a280_rom_end - (u32)cold_22a280_rom_start);
    if (cold_22a280_bss_start != cold_22a280_bss_end) {
        func_80093380(cold_22a280_bss_start, cold_22a280_bss_end - cold_22a280_bss_start);
    }
    func_801D0840();
    func_0027B2EC();
    func_80073164(0, 0x10, 0x10, 0x200, 0x10, 0x800, 0x1900);
    func_8007337C();
    func_0020BCE0();
}
