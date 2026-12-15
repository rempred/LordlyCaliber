/*
 * Boot menu overlays and scene routing
 *
 * D_801977C8 selects the update and frame handlers after an overlay loads.
 * Keep the loader, its result switch in boot_menu_update_scene_requests and
 * its LoaderArgument interpretation in boot_menu_dispatch_frame together.
 * The same menu result can request different destinations in each mode.
 *
 * The boot dispatcher treats a plain destination as a child, 0xFFFE as a
 * pop and 0x8010 as replacement with state 16. The menu switches write
 * D_800C4C26. The separate state 9 check writes g_state_slot_status.
 */

#include "common/bcopy.h"
#include "game/boot_scene_record.h"
#include "common/types.h"
#include "game/boot_mode_message_fields.h"
#include "game/cold_boot_071280.h"
#include "game/cold_boot_loader_79730.h"

typedef union {
    u8 *buffer;
    s32 value;
} LoaderArgument;

static BootSceneRecord D_8018FD50;
extern u8 D_801936E0;
static BootSceneRecord D_8018FD64;
static BootSceneRecord D_8018FD78;
static BootSceneRecord D_8018FD8C;

s32 D_801977C8;

extern u16 D_800C4C26;
extern u16 D_8018F1A2;
extern u8 D_801939D1;
static BootSceneRecord D_8018FDA0;
extern u16 g_state_slot_status;

/* Preserve separate linker boundaries even where their addresses coincide. */
extern u8 cold_079730_icache_text_start[];
extern u8 cold_079730_icache_data_start[];
extern u8 cold_079730_dcache_data_start[];
extern u8 cold_079730_dcache_bss_start[];
extern u8 cold_079730_rom_start[];
extern u8 cold_079730_rom_end[];
extern u8 cold_079730_dma_text_start[];
extern u8 cold_079730_bss_start[];
extern u8 cold_079730_bss_end[];
extern u8 cold_087200_icache_text_start[];
extern u8 cold_087200_icache_data_start[];
extern u8 cold_087200_dcache_data_start[];
extern u8 cold_087200_dcache_bss_start[];
extern u8 cold_087200_rom_start[];
extern u8 cold_087200_rom_end[];
extern u8 cold_087200_dma_text_start[];
extern u8 cold_087200_bss_start[];
extern u8 cold_087200_bss_end[];
extern u8 cold_071280_icache_text_start[];
extern u8 cold_071280_icache_data_start[];
extern u8 cold_071280_dcache_data_start[];
extern u8 cold_071280_dcache_bss_start[];
extern u8 cold_071280_rom_start[];
extern u8 cold_071280_rom_end[];
extern u8 cold_071280_dma_text_start[];
extern u8 cold_071280_bss_start[];
extern u8 cold_071280_bss_end[];

void os_inval_icache(void *, s32);
void os_inval_dcache(void *, s32);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void army_org_init_menu(void);
s32 army_org_update_menu(void);
void story_event_reload_programs(void);
int story_event_resume_dispatch(void);
void story_event_free_programs(void);
void func_00042714(void);
void army_org_draw_roster_and_windows(u8 *p);
s32 save_menu_init_pak_menu(void);

/* === Menu scene records === */

/* Return the record registered for boot state 5. */
void *boot_scene_get_state_5(void)
{
    return &D_8018FD50;
}

/*
 * Select the state 6 record by D_801936E0. Zero uses D_8018FD64
 * and any other value uses D_8018FD78.
 */
void *boot_scene_get_state_6(void)
{
    BootSceneRecord *p = &D_8018FD64;
    if (D_801936E0) {
        p = &D_8018FD78;
    }
    return p;
}

/* Return the record registered for boot state 7. */
void *boot_scene_get_state_7(void)
{
    return &D_8018FD8C;
}

/* === Menu overlay setup === */

/*
 * Load 079730 and select mode 1 after func_00079730 initializes its
 * menu state. That initializer also clears the 0x1C byte clash descriptor.
 */
void boot_menu_load_overlay_079730(void)
{
    /*
     * Each loader invalidates text and data, transfers the ROM span
     * and clears BSS only when its two boundaries differ.
     */
    os_inval_icache(cold_079730_icache_text_start,
        (u32)cold_079730_icache_data_start - (u32)cold_079730_icache_text_start);
    os_inval_dcache(cold_079730_dcache_data_start,
        (u32)cold_079730_dcache_bss_start - (u32)cold_079730_dcache_data_start);
    func_0002de50((u32)cold_079730_rom_start, cold_079730_dma_text_start,
        (u32)cold_079730_rom_end - (u32)cold_079730_rom_start);
    if (&cold_079730_bss_start[0] != &cold_079730_bss_end[0]) {
        bzero(cold_079730_bss_start,
            (u32)cold_079730_bss_end - (u32)cold_079730_bss_start);
    }
    /* Zero selects absolute lookat, hilite, matrix, slot 3, slot 4 and command counts. */
    func_00003564(0, 8, 2, 0x40, 0x40, 0x100, 0x1800);
    world_map_init();
    D_801977C8 = 1;
}

/* Load 087200, initialize army organization and publish mode 2. */
void army_org_load_menu_overlay(void)
{
    os_inval_icache(cold_087200_icache_text_start,
        (u32)cold_087200_icache_data_start - (u32)cold_087200_icache_text_start);
    os_inval_dcache(cold_087200_dcache_data_start,
        (u32)cold_087200_dcache_bss_start - (u32)cold_087200_dcache_data_start);
    func_0002de50((u32)cold_087200_rom_start, cold_087200_dma_text_start,
        (u32)cold_087200_rom_end - (u32)cold_087200_rom_start);
    if (&cold_087200_bss_start[0] != &cold_087200_bss_end[0]) {
        bzero(cold_087200_bss_start,
            (u32)cold_087200_bss_end - (u32)cold_087200_bss_start);
    }
    /* Army organization requests 0x600 slot 4 entries and 0x2200 commands. */
    func_00003564(0, 1, 1, 0x40, 1, 0x600, 0x2200);
    army_org_init_menu();
    D_801977C8 = 2;
}

/*
 * Load 071280 for mode 3. func_00071344 uses D_801939D1 to choose
 * the initial text or date. Variants 1 and 3 read a character name,
 * 2 starts at month 7 and day 25, and 0 reads D_80196A58.
 */
void boot_menu_load_name_and_date_entry(void)
{
    os_inval_icache(cold_071280_icache_text_start,
        (u32)cold_071280_icache_data_start - (u32)cold_071280_icache_text_start);
    os_inval_dcache(cold_071280_dcache_data_start,
        (u32)cold_071280_dcache_bss_start - (u32)cold_071280_dcache_data_start);
    func_0002de50((u32)cold_071280_rom_start, cold_071280_dma_text_start,
        (u32)cold_071280_rom_end - (u32)cold_071280_rom_start);
    if (&cold_071280_bss_start[0] != &cold_071280_bss_end[0]) {
        bzero(cold_071280_bss_start,
            (u32)cold_071280_bss_end - (u32)cold_071280_bss_start);
    }
    func_00003564(0, 8, 2, 0x40, 0x40, 0x100, 0x3000);
    campaign_init_name_and_date_entry();
    D_801977C8 = 3;
}

/* === Menu results and frame arguments === */

/*
 * Poll the active menu once and translate its result into a scene request.
 * Mode zero, unknown modes and unmapped results make no local request.
 * The story paths resume the saved position and use the resulting
 * D_8018F1A2 value after releasing the programs.
 */
void boot_menu_update_scene_requests(void)
{
    s32 result;
    switch (D_801977C8) {
    case 0: break;
    case 1:
        /* Result 1 pops. Results 2 and 3 request children 6 and 8. */
        switch (world_map_update()) {
        case 1: D_800C4C26 = 0xfffe; break;
        case 2: D_800C4C26 = 6; break;
        case 3: D_800C4C26 = 8; break;
        /*
         * All three results request state 2. The offer path in
         * func_00079e7c sets descriptor bit 0x08 and stores result 11.
         */
        case 9:
        case 10:
        case 11: D_800C4C26 = 2; break;
        case 12: D_800C4C26 = 1; break;
        }
        break;
    case 2:
        /*
         * Army organization pops on 1, opens state 7 on 2 and resumes
         * the story on 3. The same result numbers differ in mode 1.
         */
        result = army_org_update_menu();
        switch (result) {
        case 1: D_800C4C26 = 0xfffe; break;
        case 3:
            story_event_reload_programs();
            story_event_resume_dispatch();
            story_event_free_programs();
            D_800C4C26 = D_8018F1A2;
            break;
        case 2: D_800C4C26 = 7; break;
        }
        break;
    case 3:
        result = campaign_update_name_and_date_entry();
        switch (result) {
        case 1:
            /*
             * Army member renaming sets variant 3 and exports the member
             * index in D_801939D4. Pop back to the parent for this variant.
             * Other variants resume the story on the same result.
             */
            if (D_801939D1 == 3) {
                D_800C4C26 = 0xfffe;
            } else {
                story_event_reload_programs();
                story_event_resume_dispatch();
                story_event_free_programs();
                D_800C4C26 = D_8018F1A2;
            }
            break;
        /* Result 2 replaces the current state with 16 in this mode. */
        case 2: D_800C4C26 = 0x8010; break;
        }
        break;
    }
}

/*
 * Dispatch the frame after the empty func_00042714 hook. Mode 1 takes
 * no argument. Modes 2 and 3 interpret the word at data + 0x10 differently.
 */
void boot_menu_dispatch_frame(u8 *data)
{
    LoaderArgument *argument = (LoaderArgument *)(data + 0x10);

    func_00042714();
    switch (D_801977C8) {
    case 0:
        break;
    case 1:
        func_0007FFAC();
        break;
    case 2:
        /* Offset the pointer stored in the word by 0x200 bytes. */
        army_org_draw_roster_and_windows(argument->buffer + 0x200);
        break;
    case 3:
        /* Pass the signed word itself without adjusting it. */
        campaign_draw_name_and_date_entry(argument->value);
        break;
    }
}

/* Empty menu hook. */
void func_0005192c(void)
{
}

/* === Pak menu === */

/* Return the record registered for boot state 24. */
void *boot_scene_get_state_24(void)
{
    return &D_8018FDA0;
}

/*
 * Reuse the 071280 overlay and frame counts for the Pak initializer,
 * which sets four visible rows and 16 note slots. This path leaves
 * D_801977C8 alone and requests state 9 on a nonzero result.
 */
void boot_menu_load_pak_overlay(void)
{
    os_inval_icache(cold_071280_icache_text_start,
        (u32)cold_071280_icache_data_start - (u32)cold_071280_icache_text_start);
    os_inval_dcache(cold_071280_dcache_data_start,
        (u32)cold_071280_dcache_bss_start - (u32)cold_071280_dcache_data_start);
    func_0002de50((u32)cold_071280_rom_start, cold_071280_dma_text_start,
        (u32)cold_071280_rom_end - (u32)cold_071280_rom_start);
    if (&cold_071280_bss_start[0] != &cold_071280_bss_end[0]) {
        bzero(cold_071280_bss_start,
            (u32)cold_071280_bss_end - (u32)cold_071280_bss_start);
    }
    func_00003564(0, 8, 2, 0x40, 0x40, 0x100, 0x3000);
    if (save_menu_init_pak_menu()) {
        D_800C4C26 = 9;
    }
}

/* Request state 9 as a child when save_menu_update_pak_menu returns nonzero. */
void boot_menu_check_state_9_request(void)
{
    if (save_menu_update_pak_menu()) {
        g_state_slot_status = 9;
    }
}

/* Forward the signed word at frame offset 0x10 to the Pak entry. */
void func_00051a34(u8 *data)
{
    LoaderArgument *argument = (LoaderArgument *)(data + 0x10);
    save_menu_draw_pak_menu(argument->value);
}

static BootSceneRecord D_8018FD50 = {
    boot_menu_load_overlay_079730, boot_menu_update_scene_requests,
    (BootSceneDraw)boot_menu_dispatch_frame, func_0005192c, 0x2
};

static BootSceneRecord D_8018FD64 = {
    army_org_load_menu_overlay, boot_menu_update_scene_requests,
    (BootSceneDraw)boot_menu_dispatch_frame, 0, 0x2
};

static BootSceneRecord D_8018FD78 = {
    army_org_load_menu_overlay, boot_menu_update_scene_requests,
    (BootSceneDraw)boot_menu_dispatch_frame, 0, 0x40002
};

static BootSceneRecord D_8018FD8C = {
    boot_menu_load_name_and_date_entry, boot_menu_update_scene_requests,
    (BootSceneDraw)boot_menu_dispatch_frame, 0, 0x2
};

static BootSceneRecord D_8018FDA0 = {
    boot_menu_load_pak_overlay, boot_menu_check_state_9_request,
    (BootSceneDraw)func_00051a34, 0, 0x2
};
static u32 sMenuPadding[3] = { 0 };
