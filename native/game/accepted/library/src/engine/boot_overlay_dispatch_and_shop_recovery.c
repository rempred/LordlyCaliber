/*
 * Dispatch scene callbacks for boot states 19, 20 and 22.
 * State 20 loads the battle overlays for shop recovery. State 22 loads
 * the overlay at ROM offset 0x2447A0.
 */
#include "common/bcopy.h"
#include "game/boot_scene_record.h"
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

static BootSceneRecord D_8018FBB4;
extern u8 D_80187030;
extern u16 g_state_slot_status;
static BootSceneRecord D_8018FBC8;
static BootSceneRecord D_8018FBE0;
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

void boot_resource_probe_dispatch_prepare(s32 arg);
void campaign_summary_init(void);
s16 campaign_summary_update(void);
void func_001ED108(Descriptor15Frame *frame);
void campaign_summary_cleanup(void);
void os_inval_icache(void *, s32);
void os_inval_dcache(void *, s32);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void battle_install_overlay_callbacks(void);
void shop_recovery_init_scene(void);
void func_0000377C(void);
void battle_install_default_callbacks(void);
s16 shop_recovery_update_frame(void);
void shop_recovery_draw_scene(FbSet27 *frame);
void shop_recovery_release_scene(void);
void func_00247F4C(s32 arg);
s32 func_00248010(void);
s32 save_menu_update_load_scene(void);
void save_menu_apply_load_result(void);
void save_menu_cleanup_load_scene(void);

void *func_0004df60(void) {
    return &D_8018FBB4;
}

void func_0004df6c(void) {
    D_80187030 = 1;
    boot_resource_probe_dispatch_prepare(14);
    campaign_summary_init();
}

void func_0004df9c(void) {
    if (campaign_summary_update()) {
        g_state_slot_status = 0xFFFD;
    }
}

void func_0004dfcc(Descriptor15Frame *frame) {
    func_001ED108(frame);
}

void func_0004dfe8(void) {
    campaign_summary_cleanup();
}

void *func_0004e004(void) {
    return &D_8018FBC8;
}

void func_0004e010(void)
{
    os_inval_icache(cold_213b10_icache_text_start, cold_213b10_icache_data_start - cold_213b10_icache_text_start);
    os_inval_dcache(cold_213b10_dcache_data_start, cold_213b10_dcache_bss_start - cold_213b10_dcache_data_start);
    func_0002de50((u32)cold_213b10_rom_start, cold_213b10_dma_text_start,
        (u32)cold_213b10_rom_end - (u32)cold_213b10_rom_start);
    if (&cold_213b10_bss_start[0] != &cold_213b10_bss_end[0]) {
        bzero(cold_213b10_bss_start, cold_213b10_bss_end - cold_213b10_bss_start);
    }
    os_inval_icache(cold_22a280_icache_text_start, cold_22a280_icache_data_start - cold_22a280_icache_text_start);
    os_inval_dcache(cold_22a280_dcache_data_start, cold_22a280_dcache_bss_start - cold_22a280_dcache_data_start);
    func_0002de50((u32)cold_22a280_rom_start, cold_22a280_dma_text_start,
        (u32)cold_22a280_rom_end - (u32)cold_22a280_rom_start);
    if (&cold_22a280_bss_start[0] != &cold_22a280_bss_end[0]) {
        bzero(cold_22a280_bss_start, cold_22a280_bss_end - cold_22a280_bss_start);
    }
    battle_install_overlay_callbacks();
    shop_recovery_init_scene();
    func_00003564(0, 0x10, 0x10, 0x200, 0x10, 0x800, 0x1900);
    func_0000377C();
    battle_install_default_callbacks();
}

void func_0004e150(void) {
    if (shop_recovery_update_frame()) {
        g_state_slot_status = 0xFFFE;
    }
}

void func_0004e180(FbSet27 *frame) {
    shop_recovery_draw_scene(frame);
}

void func_0004e19c(void) {
    shop_recovery_release_scene();
}

void *func_0004e1b8(void) {
    return &D_8018FBE0;
}

void func_0004e1c4(void)
{

    os_inval_icache(cold_2447a0_icache_text_start, cold_2447a0_icache_data_start - cold_2447a0_icache_text_start);
    os_inval_dcache(cold_2447a0_dcache_data_start, cold_2447a0_dcache_bss_start - cold_2447a0_dcache_data_start);
    func_0002de50((u32)cold_2447a0_rom_start, cold_2447a0_dma_text_start,
        (u32)cold_2447a0_rom_end - (u32)cold_2447a0_rom_start);
    if (&cold_2447a0_bss_start[0] != &cold_2447a0_bss_end[0]) {
        bzero(cold_2447a0_bss_start, cold_2447a0_bss_end - cold_2447a0_bss_start);
    }
    if (D_8018FAE0 == 1) {
        func_0024A1E0();
    } else {
        func_00247F4C(D_8018FBDC);
        func_00003564(0, 2, 1, 0x20, 1, 0x800, 0x2000);
    }
}

void func_0004e2a8(void) {
    if (func_00248010() == 100) {
        g_state_slot_status = 0xFFFD;
    }
}

void func_0004e2d8(Loader244Frame *frame) {
    func_0024804C(frame);
}

void func_0004e2f4(void) {
    func_00248088();
}

void func_0004e310(void) {
    func_0000377C();
    if (save_menu_update_load_scene()) {
        save_menu_apply_load_result();
    }
}

void func_0004e344(void) {
    save_menu_cleanup_load_scene();
}

static BootSceneRecord D_8018FBB4 = {
    func_0004df6c, func_0004df9c,
    (BootSceneDraw)func_0004dfcc, func_0004dfe8, 0x8000
};

static BootSceneRecord D_8018FBC8 = {
    func_0004e010, func_0004e150,
    (BootSceneDraw)func_0004e180, func_0004e19c, 0x13C14
};

u8 D_8018FBDC = 0;

static BootSceneRecord D_8018FBE0 = {
    func_0004e1c4, func_0004e2a8,
    (BootSceneDraw)func_0004e2d8, func_0004e2f4, 0x400
};
static u32 sDispatchPadding[3] = { 0 };
