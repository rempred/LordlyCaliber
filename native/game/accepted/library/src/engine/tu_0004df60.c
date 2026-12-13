#include "common/types.h"
#include "game/boot_mode_message_fields.h"
#include "game/descriptor_15_frame.h"
#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_frame.h"

typedef struct {
    s32 m[16];
} Mtx27;

typedef struct {
    s16 v[8];
} Vtx27;

typedef struct {
    void *p0;
    void *p4;
    Mtx27 *mtx;
    void *pC;
    Vtx27 *vtx;
} FbSet27;

extern u8 D_8018FBB4[];
extern u8 D_80187030;
extern u16 g_state_slot_status;
extern u8 D_8018FBC8[];
extern u8 D_8018FBE0[];
extern u8 D_8018FAE0;
extern u8 D_8018FBDC;

/* Preserve separate linker boundaries even where their addresses coincide. */
extern u8 cold_213b10_icache_text_start[];
extern u8 cold_213b10_icache_data_start[];
extern u8 cold_213b10_dcache_data_start[];
extern u8 cold_213b10_dcache_bss_start[];
extern u8 cold_213b10_rom_start[];
extern u8 cold_213b10_rom_end[];
extern u8 cold_213b10_dma_text_start[];
extern u8 cold_213b10_bss_start[];
extern u8 cold_213b10_bss_end[];
extern u8 cold_22a280_icache_text_start[];
extern u8 cold_22a280_icache_data_start[];
extern u8 cold_22a280_dcache_data_start[];
extern u8 cold_22a280_dcache_bss_start[];
extern u8 cold_22a280_rom_start[];
extern u8 cold_22a280_rom_end[];
extern u8 cold_22a280_dma_text_start[];
extern u8 cold_22a280_bss_start[];
extern u8 cold_22a280_bss_end[];
extern u8 cold_2447a0_icache_text_start[];
extern u8 cold_2447a0_icache_data_start[];
extern u8 cold_2447a0_dcache_data_start[];
extern u8 cold_2447a0_dcache_bss_start[];
extern u8 cold_2447a0_rom_start[];
extern u8 cold_2447a0_rom_end[];
extern u8 cold_2447a0_dma_text_start[];
extern u8 cold_2447a0_bss_start[];
extern u8 cold_2447a0_bss_end[];

void D_8007485C(s32 arg);
void D_801B5A30(void);
s16 D_801B5C24(void);
void D_801B6C08(Descriptor15Frame *frame);
void D_801B5ACC(void);
void os_inval_icache(void *, s32);
void os_inval_dcache(void *, s32);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_80093380(void *destination, u32 bytes);
void func_801D0840(void);
void shop_recovery_init_scene(void);
void func_8007337C(void);
void battle_install_default_callbacks(void);
s16 D_8022857C(void);
void D_80226DA8(FbSet27 *frame);
void D_80226CC0(void);
void func_801D3FEC(s32 arg);
s32 D_801D40B0(void);
void func_0000377C(void);
s32 D_801A9388(void);
void D_801A9B1C(void);
void D_801AA0B4(void);

void *func_0004df60(void) {
    return D_8018FBB4;
}

void func_0004df6c(void) {
    D_80187030 = 1;
    D_8007485C(14);
    D_801B5A30();
}

void func_0004df9c(void) {
    if (D_801B5C24()) {
        g_state_slot_status = 0xFFFD;
    }
}

void func_0004dfcc(Descriptor15Frame *frame) {
    D_801B6C08(frame);
}

void func_0004dfe8(void) {
    D_801B5ACC();
}

void *func_0004e004(void) {
    return D_8018FBC8;
}

void func_0004e010(void)
{
    os_inval_icache(cold_213b10_icache_text_start, cold_213b10_icache_data_start - cold_213b10_icache_text_start);
    os_inval_dcache(cold_213b10_dcache_data_start, cold_213b10_dcache_bss_start - cold_213b10_dcache_data_start);
    func_0002de50((u32)cold_213b10_rom_start, cold_213b10_dma_text_start,
        (u32)cold_213b10_rom_end - (u32)cold_213b10_rom_start);
    if (&cold_213b10_bss_start[0] != &cold_213b10_bss_end[0]) {
        func_80093380(cold_213b10_bss_start, cold_213b10_bss_end - cold_213b10_bss_start);
    }
    os_inval_icache(cold_22a280_icache_text_start, cold_22a280_icache_data_start - cold_22a280_icache_text_start);
    os_inval_dcache(cold_22a280_dcache_data_start, cold_22a280_dcache_bss_start - cold_22a280_dcache_data_start);
    func_0002de50((u32)cold_22a280_rom_start, cold_22a280_dma_text_start,
        (u32)cold_22a280_rom_end - (u32)cold_22a280_rom_start);
    if (&cold_22a280_bss_start[0] != &cold_22a280_bss_end[0]) {
        func_80093380(cold_22a280_bss_start, cold_22a280_bss_end - cold_22a280_bss_start);
    }
    func_801D0840();
    shop_recovery_init_scene();
    func_80073164(0, 0x10, 0x10, 0x200, 0x10, 0x800, 0x1900);
    func_8007337C();
    battle_install_default_callbacks();
}

void func_0004e150(void) {
    if (D_8022857C()) {
        g_state_slot_status = 0xFFFE;
    }
}

void func_0004e180(FbSet27 *frame) {
    D_80226DA8(frame);
}

void func_0004e19c(void) {
    D_80226CC0();
}

void *func_0004e1b8(void) {
    return D_8018FBE0;
}

void func_0004e1c4(void)
{

    os_inval_icache(cold_2447a0_icache_text_start, cold_2447a0_icache_data_start - cold_2447a0_icache_text_start);
    os_inval_dcache(cold_2447a0_dcache_data_start, cold_2447a0_dcache_bss_start - cold_2447a0_dcache_data_start);
    func_0002de50((u32)cold_2447a0_rom_start, cold_2447a0_dma_text_start,
        (u32)cold_2447a0_rom_end - (u32)cold_2447a0_rom_start);
    if (&cold_2447a0_bss_start[0] != &cold_2447a0_bss_end[0]) {
        func_80093380(cold_2447a0_bss_start, cold_2447a0_bss_end - cold_2447a0_bss_start);
    }
    if (D_8018FAE0 == 1) {
        func_801D6280();
    } else {
        func_801D3FEC(D_8018FBDC);
        func_80073164(0, 2, 1, 0x20, 1, 0x800, 0x2000);
    }
}

void func_0004e2a8(void) {
    if (D_801D40B0() == 100) {
        g_state_slot_status = 0xFFFD;
    }
}

void func_0004e2d8(Loader244Frame *frame) {
    D_801D40EC(frame);
}

void func_0004e2f4(void) {
    D_801D4128();
}

void func_0004e310(void) {
    func_0000377C();
    if (D_801A9388()) {
        D_801A9B1C();
    }
}

void func_0004e344(void) {
    D_801AA0B4();
}
