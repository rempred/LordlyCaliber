/*
 * Boot scene records, overlay loading and state requests
 *
 * boot_state_dispatch_loop_init indexes the getter table by slot state.
 * Each getter returns a BootSceneRecord with four callback slots and a mask.
 * The records below follow the dispatcher order for entry, update, draw and exit.
 *
 * Change destinations at the g_state_slot_status writes. For the requests
 * used here, a plain state pushes a child, 0x8000 plus a state replaces the
 * current slot, and 0xFFFE returns to the parent or sets a root to state 0.
 * The two choice cycles are independent. D_8018FB34 picks a child state
 * and D_8018FB4C supplies an argument to the 23b220 overlay.
 */

#include "common/bcopy.h"
#include "game/boot_scene_record.h"
#include "common/types.h"
#include "game/battle_clash.h"
#include "game/ovl00_image.h"
#include "game/boot_mode_message_fields.h"
#include "game/descriptor_15_frame.h"

typedef struct {
    void *p0;
    void *p1;
    u8 (*mtx)[0x40];
    void *p3;
    u8 (*vtx)[0x10];
} FbSet241;

static BootSceneRecord D_8018FAE4;
extern u16 g_state_slot_status;
static BootSceneRecord D_8018FAF8;
static BootSceneRecord D_8018FB0C;
extern u16 D_80197B60;
static BootSceneRecord D_8018FB20;
extern u16 D_8018F1A2;
static s32 D_8018FB34;
static BootSceneRecord D_8018FB38;
static s32 D_8018FB4C;
static BootSceneRecord D_8018FB50;
static BootSceneRecord D_8018FB64;
static BootSceneRecord D_8018FB78;
static BootSceneRecord D_8018FB8C;
static BootSceneRecord D_8018FBA0;

/* Preserve separate linker boundaries even where their addresses coincide. */
extern u8 cold_23a3a0_icache_text_start[];
extern u8 cold_23a3a0_icache_data_start[];
extern u8 cold_23a3a0_dcache_bss_start[];
extern u8 cold_23a3a0_bss_start[];
extern u8 cold_23a3a0_bss_end[];
extern u8 cold_23a3a0_rom_start[];
extern u8 cold_23a3a0_rom_end[];
extern u8 cold_23a3a0_dcache_data_start[];
extern u8 cold_23a3a0_dma_text_start[];
extern u8 cold_213b10_icache_text_start[];
extern u8 cold_213b10_icache_data_start[];
extern u8 cold_213b10_dcache_bss_start[];
extern u8 cold_213b10_bss_start[];
extern u8 cold_213b10_bss_end[];
extern u8 cold_213b10_rom_start[];
extern u8 cold_213b10_rom_end[];
extern u8 cold_213b10_dcache_data_start[];
extern u8 cold_213b10_dma_text_start[];
extern u8 cold_22a280_icache_text_start[];
extern u8 cold_22a280_icache_data_start[];
extern u8 cold_22a280_dcache_bss_start[];
extern u8 cold_22a280_bss_start[];
extern u8 cold_22a280_bss_end[];
extern u8 cold_22a280_rom_start[];
extern u8 cold_22a280_rom_end[];
extern u8 cold_22a280_dcache_data_start[];
extern u8 cold_22a280_dma_text_start[];
extern u8 cold_23b220_icache_text_start[];
extern u8 cold_23b220_icache_data_start[];
extern u8 cold_23b220_dcache_data_start[];
extern u8 cold_23b220_dcache_bss_start[];
extern u8 cold_23b220_rom_start[];
extern u8 cold_23b220_rom_end[];
extern u8 cold_23b220_dma_text_start[];
extern u8 cold_23b220_bss_start[];
extern u8 cold_23b220_bss_end[];

void os_inval_icache(void *, s32);
void os_inval_dcache(void *, s32);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void battle_build_side_one_squad_from_template(void);
void func_0023B048(void);
void battle_install_overlay_callbacks(void);
void battle_scene_init(s32);
void func_0000377C(void);
s32 battle_call_callback_f0(void);
void func_00042714(void);
void battle_dispatch_frame_address(s32 arg);
void battle_scene_teardown(void);
void func_00049510(void);
void campaign_start_menu_init(void);
void story_event_reload_programs(void);
void story_event_free_programs(void);
s32 func_0004813C(s32 arg);
s32 campaign_start_menu_update(void);
void story_event_reset_context(void);
void campaign_start_menu_draw(void);
void campaign_start_menu_cleanup(void);
void func_0023B220(void);
void func_00242638(s32);
s32 func_00242850(void);
void func_00242988(FbSet241 *frame);
void func_002426F0(void);
s32 story_event_read_masked_rom_word(s32 arg);
void func_001D7F0C(void);
s32 func_001D8054(void);
void func_001D84AC(s32 arg);
void func_001D7FD4(void);
void campaign_intro_init(void);
s32 campaign_intro_update(void);
void campaign_intro_draw(void);
void campaign_intro_cleanup(void);
void campaign_music_menu_init(void);
s32 campaign_music_menu_update(void);
void campaign_music_menu_prepare_frame(void);
void func_001DBE0C(void);
void cutscene_caption_scene_init(void);
s16 cutscene_caption_scene_update(void);
void func_001E32E0(Descriptor15Frame *frame);
void cutscene_caption_scene_cleanup(void);
void save_menu_init_load_scene(void);
void save_menu_draw_load_scene(Descriptor15Frame *frame);

/* === Overlay transfer === */

/* Invalidate the text and data ranges, copy the ROM span and clear any BSS. */
#define LOAD_OVERLAY(name) { \
    os_inval_icache(name##_icache_text_start, name##_icache_data_start - name##_icache_text_start); \
    os_inval_dcache(name##_dcache_data_start, name##_dcache_bss_start - name##_dcache_data_start); \
    func_0002de50((u32)name##_rom_start, name##_dma_text_start, \
                  (u32)name##_rom_end - (u32)name##_rom_start); \
    if (&name##_bss_start[0] != &name##_bss_end[0]) { \
        bzero(name##_bss_start, name##_bss_end - name##_bss_start); \
    } \
}

/* === Initial scene records and replacement requests === */

/* Return the state 1 scene record without running a callback. */
void *boot_scene_get_state_1(void) {
    return &D_8018FAE4;
}

/* Pass -1 to func_00067320 before requesting replacement with state 14. */
void boot_scene_request_state_14(void) {
    func_00067320(-1);
    g_state_slot_status = 0x800E;
}

/* Return the scene record for slot state 21. */
void *boot_scene_get_state_21(void) {
    return &D_8018FAF8;
}

/* Pass 0x29 to func_00067320 and replace the current state with 20. */
void boot_scene_request_state_20(void) {
    func_00067320(0x29);
    g_state_slot_status = 0x8014;
}

/* Return the scene record selected by state 14. */
void *boot_scene_get_state_14(void) {
    return &D_8018FB0C;
}

/* === Battle clash setup === */

/*
 * Select the optional 23a3a0 entry from the prepared clash, then load
 * both battle overlays. Keep this priority in step with the first test
 * in cutscene_prepare_battle_or_script_launch when changing clash routes.
 */
void battle_load_clash_overlays(void)
{
    /*
     * Test the descriptor byte. The 0x08 in each BattleSideSource is a
     * separate terrain defense flag and cannot trigger this branch.
     */
    if ((g_battle_clash_descriptor.flags & 8) || D_80197B60 != 0) {
        LOAD_OVERLAY(cold_23a3a0);
        battle_build_side_one_squad_from_template();
    } else if (g_battle_clash_descriptor.flags & 0x40) {
        /*
         * stage_prepare_battle_clash sets 0x40 for second_index >= 256.
         * A nonzero D_80197B60 or descriptor bit 0x08 already took priority.
         */
        LOAD_OVERLAY(cold_23a3a0);
        func_0023B048();
    }
    /* Even a clash with neither optional trigger loads this pair in order. */
    LOAD_OVERLAY(cold_213b10);
    LOAD_OVERLAY(cold_22a280);
    battle_install_overlay_callbacks();
    battle_scene_init(0);
    /* Set absolute lookat, hilite, matrix, slot 3, slot 4 and command counts. */
    func_00003564(0, 16, 16, 0x200, 16, 0x800, 0x1900);
    func_0000377C();
}

/* Set the boot resource byte to 1 and discard the battle_call_callback_f0 result. */
void func_0004d88c(void) {
    func_0000377C();
    battle_call_callback_f0();
}

/* Forward arg to battle_dispatch_frame_address after the empty func_00042714 hook. */
void func_0004d8b0(s32 arg) {
    func_00042714();
    battle_dispatch_frame_address(arg);
}

/* Call battle_scene_teardown unconditionally, also used during battle cleanup. */
void func_0004d8dc(void) {
    battle_scene_teardown();
}

/* === State 4 reset and story routing === */

/*
 * Reset shared state before returning the state 4 record. This clears
 * D_801936E0 and D_80196AEC, which gate the extra panel input call.
 * D_801936E0 also selects the scene record for state 6.
 */
void *boot_scene_get_state_4(void) {
    func_00049510();
    return &D_8018FB20;
}

/* Forward to campaign_start_menu_init without writing a scene request here. */
void func_0004d91c(void) {
    campaign_start_menu_init();
}

/*
 * Decode one campaign_start_menu_update result. Result 1 starts story dispatch, 2 replaces
 * the current scene, 3 pushes a fixed child and 4 alternates children.
 * Other results leave the request untouched here.
 */
void boot_scene_route_story_and_state_requests(void) {
    switch (campaign_start_menu_update()) {
        case 1:
            /*
             * Start with mask 1 and publish the story request after freeing
             * the programs. The return from func_0004813C is discarded.
             */
            story_event_reset_context();
            story_event_reload_programs();
            func_0004813C(1);
            story_event_free_programs();
            g_state_slot_status = D_8018F1A2;
            break;
        case 2:
            /* Replace with state 18. */
            g_state_slot_status = 0x8012;
            break;
        case 3:
            /* Push state 23, keeping the current slot as its parent. */
            g_state_slot_status = 0x17;
            break;
        case 4:
            /*
             * Only 0 and 1 request states 11 and 12 respectively. The
             * selector advances even when neither case writes a request.
             */
            switch (D_8018FB34) {
                case 0:
                    g_state_slot_status = 0xB;
                    break;
                case 1:
                    g_state_slot_status = 0xC;
                    break;
            }
            D_8018FB34 = (D_8018FB34 + 1) % 2;
            break;
    }
}

/* Delegate to campaign_start_menu_draw with no local state test. */
void func_0004da40(void) {
    campaign_start_menu_draw();
}

/* Delegate to campaign_start_menu_cleanup with no local state test. */
void func_0004da5c(void) {
    campaign_start_menu_cleanup();
}

/* === State 12 record and the three way overlay selector === */

/* Return the state 12 scene record. */
void *boot_scene_get_state_12(void) {
    return &D_8018FB38;
}

/*
 * Load 213b10 followed by 23b220 and pass the current selector to
 * func_00242638. Loading leaves the selector unchanged here.
 */
void boot_scene_load_overlay_pair_213b10_23b220(void)
{
    LOAD_OVERLAY(cold_213b10);
    LOAD_OVERLAY(cold_23b220);
    func_0023B220();
    func_00242638(D_8018FB4C);
    /* Use absolute frame counts with 0x240 slot 4 entries and 0x2000 commands. */
    func_00003564(0, 1, 1, 0x80, 1, 0x240, 0x2000);
    func_0000377C();
}

/* Set the resource byte and request a pop only for signed results 1 and 2. */
void boot_scene_pop_on_result_1_or_2(void) {
    s32 state;
    func_0000377C();
    state = func_00242850();
    if (state < 3) {
        if (state > 0) {
            g_state_slot_status = 0xFFFE;
        }
    }
}

/* Pass the complete FbSet241 frame to func_00242988. */
void func_0004dc04(FbSet241 *frame) {
    func_00242988(frame);
}

/* Call func_002426F0 before cycling the next overlay argument through 0, 1, 2. */
void boot_scene_advance_three_way_selector(void) {
    func_002426F0();
    D_8018FB4C = (D_8018FB4C + 1) % 3;
}

/* === State 9 record and cached ROM bit test === */

/*
 * Return the state 9 scene record. The following gates read bit 0 of
 * the word cached by story_event_read_masked_rom_word.
 */
void *boot_scene_get_state_9(void) {
    return &D_8018FB50;
}

/* Call func_001D7F0C only with the cached bit clear. */
void func_0004dc80(void) {
    if (!story_event_read_masked_rom_word(1)) {
        func_001D7F0C();
    }
}

/*
 * Replace with state 10 if bit 0 is set. Only a clear bit polls func_001D8054,
 * whose nonzero result requests the same replacement.
 */
void boot_scene_check_state_10_request(void) {
    if (story_event_read_masked_rom_word(1) || func_001D8054()) {
        g_state_slot_status = 0x800A;
    }
}

/* Forward arg to func_001D84AC only with the cached bit clear. */
void func_0004dce8(s32 arg) {
    if (!story_event_read_masked_rom_word(1)) {
        func_001D84AC(arg);
    }
}

/* Call func_001D7FD4 only with the cached bit clear. */
void func_0004dd20(void) {
    if (!story_event_read_masked_rom_word(1)) {
        func_001D7FD4();
    }
}

/* === State 10 record and return to state 4 === */

/* Return the state 10 scene record. */
void *boot_scene_get_state_10(void) {
    return &D_8018FB64;
}

/* Forward directly to campaign_intro_init. */
void func_0004dd58(void) {
    campaign_intro_init();
}

/* A nonzero campaign_intro_update result requests state 4 in the current slot. */
void boot_scene_check_state_4_request(void) {
    if (campaign_intro_update()) {
        g_state_slot_status = 0x8004;
    }
}

/* Forward directly to campaign_intro_draw. */
void func_0004dda0(void) {
    campaign_intro_draw();
}

/* Forward directly to campaign_intro_cleanup. */
void func_0004ddbc(void) {
    campaign_intro_cleanup();
}

/* === Scene records and callbacks for later requests === */

/* Return the state 16 scene record. */
void *boot_scene_get_state_16(void) {
    return &D_8018FB78;
}

/* Forward directly to campaign_music_menu_init. */
void func_0004dde4(void) {
    campaign_music_menu_init();
}

/* Discard the signed result from campaign_music_menu_update. */
void func_0004de00(void) {
    campaign_music_menu_update();
}

/* Forward directly to campaign_music_menu_prepare_frame. */
void func_0004de1c(void) {
    campaign_music_menu_prepare_frame();
}

/* Forward directly to func_001DBE0C. */
void func_0004de38(void) {
    func_001DBE0C();
}

/* Return the state 17 scene record. */
void *boot_scene_get_state_17(void) {
    return &D_8018FB8C;
}

/* Forward directly to cutscene_caption_scene_init. */
void func_0004de60(void) {
    cutscene_caption_scene_init();
}

/* Only the signed halfword result -1 requests a pop. */
void boot_scene_pop_on_negative_one(void) {
    if (cutscene_caption_scene_update() == -1) {
        g_state_slot_status = 0xFFFE;
    }
}

/* Pass the descriptor 15 frame through to func_001E32E0. */
void func_0004deb4(Descriptor15Frame *frame) {
    func_001E32E0(frame);
}

/*
 * Call cutscene_caption_scene_cleanup and start story dispatch with mask 1. This path omits
 * the explicit story_event_reset_context call used by result 1 above.
 * The next scene comes from D_8018F1A2 after the programs are released.
 */
void boot_scene_restart_story_dispatch(void) {
    cutscene_caption_scene_cleanup();
    story_event_reload_programs();
    func_0004813C(1);
    story_event_free_programs();
    g_state_slot_status = D_8018F1A2;
}

/* Set the boot resource byte to 1 after save_menu_init_load_scene returns. */
void func_0004df14(void) {
    save_menu_init_load_scene();
    func_0000377C();
}

/* Pass the descriptor 15 frame through to save_menu_draw_load_scene. */
void func_0004df38(Descriptor15Frame *frame) {
    save_menu_draw_load_scene(frame);
}

/* Return the state 18 record requested by routing result 2. */
void *boot_scene_get_state_18(void) {
    return &D_8018FBA0;
}

void func_0004e310(void);
void func_0004e344(void);

u8 D_8018FAE0 = 0;
static BootSceneRecord D_8018FAE4 = {
    boot_scene_request_state_14, 0,
    0, 0, 0x1
};

static BootSceneRecord D_8018FAF8 = {
    boot_scene_request_state_20, 0,
    0, 0, 0x1
};

static BootSceneRecord D_8018FB0C = {
    battle_load_clash_overlays, func_0004d88c,
    (BootSceneDraw)func_0004d8b0, func_0004d8dc, 0x3C00
};

static BootSceneRecord D_8018FB20 = {
    func_0004d91c, boot_scene_route_story_and_state_requests,
    (BootSceneDraw)func_0004da40, func_0004da5c, 0x8000
};

static s32 D_8018FB34 = 0;

static BootSceneRecord D_8018FB38 = {
    boot_scene_load_overlay_pair_213b10_23b220, boot_scene_pop_on_result_1_or_2,
    (BootSceneDraw)func_0004dc04, boot_scene_advance_three_way_selector, 0x3C00
};

static s32 D_8018FB4C = 0;

static BootSceneRecord D_8018FB50 = {
    func_0004dc80, boot_scene_check_state_10_request,
    (BootSceneDraw)func_0004dce8, func_0004dd20, 0x8000
};

static BootSceneRecord D_8018FB64 = {
    func_0004dd58, boot_scene_check_state_4_request,
    (BootSceneDraw)func_0004dda0, func_0004ddbc, 0x8000
};

static BootSceneRecord D_8018FB78 = {
    func_0004dde4, func_0004de00,
    (BootSceneDraw)func_0004de1c, func_0004de38, 0x8000
};

static BootSceneRecord D_8018FB8C = {
    func_0004de60, boot_scene_pop_on_negative_one,
    (BootSceneDraw)func_0004deb4, boot_scene_restart_story_dispatch, 0x8000
};

static BootSceneRecord D_8018FBA0 = {
    func_0004df14, func_0004e310,
    (BootSceneDraw)func_0004df38, func_0004e344, 0x8000
};
