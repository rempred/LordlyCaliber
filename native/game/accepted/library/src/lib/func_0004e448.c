#include "game/launch_config.h"
#include "game/battle_clash.h"
extern u16 D_80197B60;
extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern void func_80093380(void *, s32);
extern void func_801D0A8C(void);
extern void func_801D14E8(void);
extern void func_801D0840(void);
extern void func_801AFC0C(s32);
#include "game/boot_mode_message_fields.h"

/* These are separate linker boundaries even where their addresses coincide.
 * The original loader subtracts boundaries and conditionally clears each BSS. */
extern u8 cold_23a3a0_icache_text_start[], cold_23a3a0_icache_data_start[];
extern u8 cold_23a3a0_dcache_bss_start[], cold_23a3a0_bss_start[], cold_23a3a0_bss_end[];
extern u8 cold_23a3a0_rom_start[], cold_23a3a0_rom_end[];
extern u8 cold_23a3a0_dcache_data_start[], cold_23a3a0_dma_text_start[];
extern u8 cold_213b10_icache_text_start[], cold_213b10_icache_data_start[];
extern u8 cold_213b10_dcache_bss_start[], cold_213b10_bss_start[], cold_213b10_bss_end[];
extern u8 cold_213b10_rom_start[], cold_213b10_rom_end[];
extern u8 cold_213b10_dcache_data_start[], cold_213b10_dma_text_start[];
extern u8 cold_22a280_icache_text_start[], cold_22a280_icache_data_start[];
extern u8 cold_22a280_dcache_bss_start[], cold_22a280_bss_start[], cold_22a280_bss_end[];
extern u8 cold_22a280_rom_start[], cold_22a280_rom_end[];
extern u8 cold_22a280_dcache_data_start[], cold_22a280_dma_text_start[];

extern u16 D_800E9C0C, D_80190F30, D_8018F1A0;
extern u8 D_8022A999, D_8018FC19, D_8022A980;
extern Func0004ED60Launch D_80190C80;
extern void *D_80197AF0;
extern void *resource_alloc(u32);
extern void func_0020BCE0(void);
#include "game/ovl14_scene.h"

void func_0004e448(void)
{
    Func0004ED60Launch launch;
    u16 *request;
    D_8022A999 = 0;
    D_80190F30 = D_800E9C0C;
    if ((g_battle_clash_descriptor.flags & 8) || D_80197B60 != 0) {
        os_inval_icache(cold_23a3a0_icache_text_start, cold_23a3a0_icache_data_start - cold_23a3a0_icache_text_start);
        os_inval_dcache(cold_23a3a0_dcache_data_start, cold_23a3a0_dcache_bss_start - cold_23a3a0_dcache_data_start);
        func_0002de50((u32)cold_23a3a0_rom_start, cold_23a3a0_dma_text_start,
            (u32)cold_23a3a0_rom_end - (u32)cold_23a3a0_rom_start);
        if (cold_23a3a0_bss_start != cold_23a3a0_bss_end) {
            func_80093380(cold_23a3a0_bss_start, cold_23a3a0_bss_end - cold_23a3a0_bss_start);
        }
        func_801D0A8C();
    } else if (g_battle_clash_descriptor.flags & 0x40) {
        os_inval_icache(cold_23a3a0_icache_text_start, cold_23a3a0_icache_data_start - cold_23a3a0_icache_text_start);
        os_inval_dcache(cold_23a3a0_dcache_data_start, cold_23a3a0_dcache_bss_start - cold_23a3a0_dcache_data_start);
        func_0002de50((u32)cold_23a3a0_rom_start, cold_23a3a0_dma_text_start,
            (u32)cold_23a3a0_rom_end - (u32)cold_23a3a0_rom_start);
        if (cold_23a3a0_bss_start != cold_23a3a0_bss_end) {
            func_80093380(cold_23a3a0_bss_start, cold_23a3a0_bss_end - cold_23a3a0_bss_start);
        }
        func_801D14E8();
    }
    launch = D_80190C80;
    func_0004ed60(D_8018F1A0 & 0x3FFF, &launch);
    if (launch.field_6 == 1) D_80197AF0 = resource_alloc(0x25800);
    else D_80197AF0 = 0;
    func_0020BCE0();
    request = &D_8018F1A0;
    if ((*request & 0x8000) || *request == 0) {
        D_8018FC19 = 2;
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
        *request = 0;
        func_801D0840();
        func_801AFC0C(0);
        func_80073164(0, 16, 16, 0x200, 16, 0x800, 0x1900);
        D_8022A980 = 0xFF;
    } else {
        func_80073164(0, 8, 8, 0x400, 8, 0x800, 0x2400);
        func_00282F58();
    }
}
