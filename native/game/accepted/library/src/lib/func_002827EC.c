typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;

void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_002836B0(signed char);
s32 func_00283E14(s32);
int func_80076F5C(unsigned short, void *, short, short, short, short, unsigned short);
void func_8024026C(void);
void memset_00023780(void *, s32);
void os_inval_dcache(void *, s32);
void os_inval_icache(void *, s32);

extern u8 overlay_286bd0_icache_text_start[];
extern u8 overlay_286bd0_icache_data_start[];
extern u8 overlay_286bd0_dcache_data_start[];
extern u8 overlay_286bd0_dcache_bss_start[];
extern u8 overlay_286bd0_dma_rom_start[];
extern u8 overlay_286bd0_dma_rom_end[];
extern u8 overlay_286bd0_dma_text_start[];
extern u8 overlay_286bd0_bss_start[];
extern u8 overlay_286bd0_bss_end[];
extern u8 overlay_29a4c0_icache_text_start[];
extern u8 overlay_29a4c0_icache_data_start[];
extern u8 overlay_29a4c0_dcache_data_start[];
extern u8 overlay_29a4c0_dcache_bss_start[];
extern u8 overlay_29a4c0_dma_rom_start[];
extern u8 overlay_29a4c0_dma_rom_end[];
extern u8 overlay_29a4c0_dma_text_start[];
extern u8 overlay_29a4c0_bss_start[];
extern u8 overlay_29a4c0_bss_end[];
extern u8 overlay_2a8d20_icache_text_start[];
extern u8 overlay_2a8d20_icache_data_start[];
extern u8 overlay_2a8d20_dcache_data_start[];
extern u8 overlay_2a8d20_dcache_bss_start[];
extern u8 overlay_2a8d20_dma_rom_start[];
extern u8 overlay_2a8d20_dma_rom_end[];
extern u8 overlay_2a8d20_dma_text_start[];
extern u8 overlay_2a8d20_bss_start[];
extern u8 overlay_2a8d20_bss_end[];
extern u8 overlay_2ae3c0_icache_text_start[];
extern u8 overlay_2ae3c0_icache_data_start[];
extern u8 overlay_2ae3c0_dcache_data_start[];
extern u8 overlay_2ae3c0_dcache_bss_start[];
extern u8 overlay_2ae3c0_dma_rom_start[];
extern u8 overlay_2ae3c0_dma_rom_end[];
extern u8 overlay_2ae3c0_dma_text_start[];
extern u8 overlay_2ae3c0_bss_start[];
extern u8 overlay_2ae3c0_bss_end[];
#include "game/ovl14_scene.h"
extern u8 resource_80225C08[];
extern u8 resource_80225F40[];
extern u8 resource_80226324[];
extern u8 resource_8022643C[];
extern u8 D_800E7A33;

void func_002827EC(s32 arg0, s32 arg1) {
    s32 scene_id;
    s32 resolved_scene_id;
    u8 *flags_ptr;
    u32 flags_val;

    scene_id = arg0;
    resolved_scene_id = 0;
    if (arg1 == -1) {
        goto block_2;
    }
    *(s16 *)0x8022A994 = arg1;
block_2:
    if (scene_id >= -2) {
        goto block_4;
    }
    resolved_scene_id = func_00283E14(*(s16 *)0x8022A994);
block_4:
    if (resolved_scene_id == 0) {
        goto block_6;
    }
    scene_id = resolved_scene_id;
    goto block_8;
block_6:
block_8:
    if (scene_id == -2) {
        goto block_10;
    }
    *(s8 *)0x8022AC80 = scene_id;
block_10:
    if ((u32) (scene_id + 0xA) >= 9U) {
        goto block_44;
    }
    switch (scene_id) {
    case -9:
        os_inval_icache(overlay_29a4c0_icache_text_start, overlay_29a4c0_icache_data_start - overlay_29a4c0_icache_text_start);
        os_inval_dcache(overlay_29a4c0_dcache_data_start, overlay_29a4c0_dcache_bss_start - overlay_29a4c0_dcache_data_start);
        func_0002de50((u32)overlay_29a4c0_dma_rom_start, overlay_29a4c0_dma_text_start,
            (u32)overlay_29a4c0_dma_rom_end - (u32)overlay_29a4c0_dma_rom_start);
        if (overlay_29a4c0_bss_start != overlay_29a4c0_bss_end)
            memset_00023780(overlay_29a4c0_bss_start, overlay_29a4c0_bss_end - overlay_29a4c0_bss_start);
        os_inval_icache(overlay_2a8d20_icache_text_start, overlay_2a8d20_icache_data_start - overlay_2a8d20_icache_text_start);
        os_inval_dcache(overlay_2a8d20_dcache_data_start, overlay_2a8d20_dcache_bss_start - overlay_2a8d20_dcache_data_start);
        func_0002de50((u32)overlay_2a8d20_dma_rom_start, overlay_2a8d20_dma_text_start,
            (u32)overlay_2a8d20_dma_rom_end - (u32)overlay_2a8d20_dma_rom_start);
        if (overlay_2a8d20_bss_start != overlay_2a8d20_bss_end)
            memset_00023780(overlay_2a8d20_bss_start, overlay_2a8d20_bss_end - overlay_2a8d20_bss_start);
        func_002836B0(2);
        *(s8 *)0x8022A981 = 2;
        func_80076F5C(0xC000, resource_80226324, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    case -8:
        os_inval_icache(overlay_286bd0_icache_text_start, overlay_286bd0_icache_data_start - overlay_286bd0_icache_text_start);
        os_inval_dcache(overlay_286bd0_dcache_data_start, overlay_286bd0_dcache_bss_start - overlay_286bd0_dcache_data_start);
        func_0002de50((u32)overlay_286bd0_dma_rom_start, overlay_286bd0_dma_text_start,
            (u32)overlay_286bd0_dma_rom_end - (u32)overlay_286bd0_dma_rom_start);
        if (overlay_286bd0_bss_start != overlay_286bd0_bss_end)
            memset_00023780(overlay_286bd0_bss_start, overlay_286bd0_bss_end - overlay_286bd0_bss_start);
        func_002836B0(2);
        *(s8 *)0x8022A980 = 0;
        if (*(s16 *)0x8022A994 != 0)
            goto resource_nonzero;
        func_80076F5C(0xC000, resource_80225C08, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
resource_nonzero:
        func_80076F5C(0xC000, resource_80225F40, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    case -7:
        *(s8 *)0x8022A980 = 0;
        os_inval_icache(overlay_29a4c0_icache_text_start, overlay_29a4c0_icache_data_start - overlay_29a4c0_icache_text_start);
        os_inval_dcache(overlay_29a4c0_dcache_data_start, overlay_29a4c0_dcache_bss_start - overlay_29a4c0_dcache_data_start);
        func_0002de50((u32)overlay_29a4c0_dma_rom_start, overlay_29a4c0_dma_text_start,
            (u32)overlay_29a4c0_dma_rom_end - (u32)overlay_29a4c0_dma_rom_start);
        if (overlay_29a4c0_bss_start != overlay_29a4c0_bss_end)
            memset_00023780(overlay_29a4c0_bss_start, overlay_29a4c0_bss_end - overlay_29a4c0_bss_start);
        os_inval_icache(overlay_2ae3c0_icache_text_start, overlay_2ae3c0_icache_data_start - overlay_2ae3c0_icache_text_start);
        os_inval_dcache(overlay_2ae3c0_dcache_data_start, overlay_2ae3c0_dcache_bss_start - overlay_2ae3c0_dcache_data_start);
        func_0002de50((u32)overlay_2ae3c0_dma_rom_start, overlay_2ae3c0_dma_text_start,
            (u32)overlay_2ae3c0_dma_rom_end - (u32)overlay_2ae3c0_dma_rom_start);
        if (overlay_2ae3c0_bss_start != overlay_2ae3c0_bss_end)
            memset_00023780(overlay_2ae3c0_bss_start, overlay_2ae3c0_bss_end - overlay_2ae3c0_bss_start);
        *(s32 *)0x8022A970 = 0;
        func_002836B0(0);
        func_80076F5C(0xC000, resource_80225A1C, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    case -6:
        os_inval_icache(overlay_29a4c0_icache_text_start, overlay_29a4c0_icache_data_start - overlay_29a4c0_icache_text_start);
        os_inval_dcache(overlay_29a4c0_dcache_data_start, overlay_29a4c0_dcache_bss_start - overlay_29a4c0_dcache_data_start);
        func_0002de50((u32)overlay_29a4c0_dma_rom_start, overlay_29a4c0_dma_text_start,
            (u32)overlay_29a4c0_dma_rom_end - (u32)overlay_29a4c0_dma_rom_start);
        if (overlay_29a4c0_bss_start != overlay_29a4c0_bss_end)
            memset_00023780(overlay_29a4c0_bss_start, overlay_29a4c0_bss_end - overlay_29a4c0_bss_start);
        os_inval_icache(overlay_2a8d20_icache_text_start, overlay_2a8d20_icache_data_start - overlay_2a8d20_icache_text_start);
        os_inval_dcache(overlay_2a8d20_dcache_data_start, overlay_2a8d20_dcache_bss_start - overlay_2a8d20_dcache_data_start);
        func_0002de50((u32)overlay_2a8d20_dma_rom_start, overlay_2a8d20_dma_text_start,
            (u32)overlay_2a8d20_dma_rom_end - (u32)overlay_2a8d20_dma_rom_start);
        if (overlay_2a8d20_bss_start != overlay_2a8d20_bss_end)
            memset_00023780(overlay_2a8d20_bss_start, overlay_2a8d20_bss_end - overlay_2a8d20_bss_start);
        func_002836B0(2);
        *(s8 *)0x8022A981 = 1;
        func_80076F5C(0xC000, resource_80226324, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    case -4:
        *(s8 *)0x8022A980 = 0;
        os_inval_icache(overlay_29a4c0_icache_text_start, overlay_29a4c0_icache_data_start - overlay_29a4c0_icache_text_start);
        os_inval_dcache(overlay_29a4c0_dcache_data_start, overlay_29a4c0_dcache_bss_start - overlay_29a4c0_dcache_data_start);
        func_0002de50((u32)overlay_29a4c0_dma_rom_start, overlay_29a4c0_dma_text_start,
            (u32)overlay_29a4c0_dma_rom_end - (u32)overlay_29a4c0_dma_rom_start);
        if (overlay_29a4c0_bss_start != overlay_29a4c0_bss_end)
            memset_00023780(overlay_29a4c0_bss_start, overlay_29a4c0_bss_end - overlay_29a4c0_bss_start);
        os_inval_icache(overlay_2ae3c0_icache_text_start, overlay_2ae3c0_icache_data_start - overlay_2ae3c0_icache_text_start);
        os_inval_dcache(overlay_2ae3c0_dcache_data_start, overlay_2ae3c0_dcache_bss_start - overlay_2ae3c0_dcache_data_start);
        func_0002de50((u32)overlay_2ae3c0_dma_rom_start, overlay_2ae3c0_dma_text_start,
            (u32)overlay_2ae3c0_dma_rom_end - (u32)overlay_2ae3c0_dma_rom_start);
        if (overlay_2ae3c0_bss_start != overlay_2ae3c0_bss_end)
            memset_00023780(overlay_2ae3c0_bss_start, overlay_2ae3c0_bss_end - overlay_2ae3c0_bss_start);
        func_8024026C();
        func_80076F5C(0xC000, resource_80225A1C, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    case -10:
    case -3:
        *(s8 *)0x8022A980 = 0;
        os_inval_icache(overlay_29a4c0_icache_text_start, overlay_29a4c0_icache_data_start - overlay_29a4c0_icache_text_start);
        os_inval_dcache(overlay_29a4c0_dcache_data_start, overlay_29a4c0_dcache_bss_start - overlay_29a4c0_dcache_data_start);
        func_0002de50((u32)overlay_29a4c0_dma_rom_start, overlay_29a4c0_dma_text_start,
            (u32)overlay_29a4c0_dma_rom_end - (u32)overlay_29a4c0_dma_rom_start);
        if (overlay_29a4c0_bss_start != overlay_29a4c0_bss_end)
            memset_00023780(overlay_29a4c0_bss_start, overlay_29a4c0_bss_end - overlay_29a4c0_bss_start);
        os_inval_icache(overlay_2a8d20_icache_text_start, overlay_2a8d20_icache_data_start - overlay_2a8d20_icache_text_start);
        os_inval_dcache(overlay_2a8d20_dcache_data_start, overlay_2a8d20_dcache_bss_start - overlay_2a8d20_dcache_data_start);
        func_0002de50((u32)overlay_2a8d20_dma_rom_start, overlay_2a8d20_dma_text_start,
            (u32)overlay_2a8d20_dma_rom_end - (u32)overlay_2a8d20_dma_rom_start);
        if (overlay_2a8d20_bss_start != overlay_2a8d20_bss_end)
            memset_00023780(overlay_2a8d20_bss_start, overlay_2a8d20_bss_end - overlay_2a8d20_bss_start);
        func_002836B0(2);
        func_80076F5C(0xC000, resource_802260F0, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    case -2:
        flags_ptr = &D_800E7A33;
        flags_val = *flags_ptr;
        *flags_ptr = flags_val | 8;
        func_80076F5C(0xC000, resource_8022643C, 0, 0, 0x13F, 0xEF, 0xFFFF);
        break;
    }
block_44:
    return;
}
