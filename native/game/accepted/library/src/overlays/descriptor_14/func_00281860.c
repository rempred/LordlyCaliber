#include "common/types.h"
#include "game/ovl14_scene.h"
#include "game/boot_mode_message_fields.h"

extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern u8 cold_213b10_icache_text_start[], cold_213b10_icache_data_start[];
extern u8 cold_213b10_dcache_bss_start[], cold_213b10_bss_start[], cold_213b10_bss_end[];
extern u8 cold_213b10_rom_start[], cold_213b10_rom_end[];
extern u8 cold_213b10_dcache_data_start[], cold_213b10_dma_text_start[];
extern u8 cold_22a280_icache_text_start[], cold_22a280_icache_data_start[];
extern u8 cold_22a280_dcache_bss_start[], cold_22a280_bss_start[], cold_22a280_bss_end[];
extern u8 cold_22a280_rom_start[], cold_22a280_rom_end[];
extern u8 cold_22a280_dcache_data_start[], cold_22a280_dma_text_start[];
void memset_00023780(void *buffer, int bytes);
void func_00213B10(void);
u8 func_002836BC(void);
void func_002AC11C(void);
void func_0020BD5C(int selector);
int func_0020BCF4(void);
void func_00048294(void);
int func_00048024(void);
void func_000466f4(void);
extern u8 D_8022A980;

void func_00281860(void)
{
    if ((u8)(func_002836BC() ^ 0xD7) == 0) {
        func_002AC11C();
        func_0029DA44(0);
        os_inval_icache(cold_213b10_icache_text_start, cold_213b10_icache_data_start - cold_213b10_icache_text_start);
        os_inval_dcache(cold_213b10_dcache_data_start, cold_213b10_dcache_bss_start - cold_213b10_dcache_data_start);
        func_0002de50((u32)cold_213b10_rom_start, cold_213b10_dma_text_start,
            (u32)cold_213b10_rom_end - (u32)cold_213b10_rom_start);
        if (cold_213b10_bss_start != cold_213b10_bss_end) {
            memset_00023780(cold_213b10_bss_start, cold_213b10_bss_end - cold_213b10_bss_start);
        }
        os_inval_icache(cold_22a280_icache_text_start, cold_22a280_icache_data_start - cold_22a280_icache_text_start);
        os_inval_dcache(cold_22a280_dcache_data_start, cold_22a280_dcache_bss_start - cold_22a280_dcache_data_start);
        func_0002de50((u32)cold_22a280_rom_start, cold_22a280_dma_text_start,
            (u32)cold_22a280_rom_end - (u32)cold_22a280_rom_start);
        if (cold_22a280_bss_start != cold_22a280_bss_end) {
            memset_00023780(cold_22a280_bss_start, cold_22a280_bss_end - cold_22a280_bss_start);
        }
        func_00213B10();
        func_001F32C0(0);
        func_80073164(0, 16, 16, 0x200, 16, 0x800, 0x1900);
        func_0020BD5C(2);
        func_0020BCF4();
        func_00048294();
        func_00048024();
        func_000466f4();
        D_8022A980 = 0xFF;
    }
}
