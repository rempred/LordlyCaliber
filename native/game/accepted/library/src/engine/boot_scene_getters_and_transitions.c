/*
 * Boot scene records, overlay loading and state requests
 *
 * boot_state_dispatch_loop_init indexes the getter table by slot state.
 * Each getter returns a BootScene record with four callbacks and a mask.
 * The arrays here expose addresses only. Callback order in this file does
 * not establish which slot in a record holds a particular function.
 *
 * Change destinations at the g_state_slot_status writes. For the requests
 * used here, a plain state pushes a child, 0x8000 plus a state replaces the
 * current slot, and 0xFFFE returns to the parent or sets a root to state 0.
 * The two choice cycles are independent. D_8018FB34 picks a child state
 * and D_8018FB4C supplies an argument to the 23b220 overlay.
 */

#include "common/types.h"
#include "game/battle_clash.h"
#include "game/boot_mode_message_fields.h"
#include "game/descriptor_15_frame.h"

typedef struct {
    void *p0;
    void *p1;
    u8 (*mtx)[0x40];
    void *p3;
    u8 (*vtx)[0x10];
} FbSet241;

extern u8 D_8018FAE4[];
extern u16 g_state_slot_status;
extern u8 D_8018FAF8[];
extern u8 D_8018FB0C[];
extern u16 D_80197B60;
extern u8 D_8018FB20[];
extern u16 D_8018F1A2;
extern s32 D_8018FB34;
extern u8 D_8018FB38[];
extern s32 D_8018FB4C;
extern u8 D_8018FB50[];
extern u8 D_8018FB64[];
extern u8 D_8018FB78[];
extern u8 D_8018FB8C[];
extern u8 D_8018FBA0[];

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

void D_80198080(s32 arg);
void os_inval_icache(void *, s32);
void os_inval_dcache(void *, s32);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_80093380(void *destination, u32 bytes);
void func_801D0A8C(void);
void func_801D14E8(void);
void func_801D0840(void);
void func_801AFC0C(s32);
void func_8007337C(void);
void func_0000377C(void);
s32 D_801C8864(void);
void func_00042714(void);
void D_801C889C(s32 arg);
void D_801B00B0(void);
void func_00049510(void);
void D_8019B2E0(void);
void story_event_reload_programs(void);
void story_event_free_programs(void);
s32 func_0004813c(s32 arg);
s32 D_8019BCEC(void);
void story_event_reset_context(void);
void D_8019D548(void);
void D_8019B6D8(void);
void func_801E6FB0(void);
void func_801EE3C8(s32);
s32 D_801EE5E0(void);
void D_801EE718(FbSet241 *frame);
void D_801EE480(void);
s32 story_event_read_masked_rom_word(s32 arg);
void D_801A1A0C(void);
s32 D_801A1B54(void);
void D_801A1FAC(s32 arg);
void D_801A1AD4(void);
void D_801A39F0(void);
s32 D_801A3C80(void);
void D_801A40CC(void);
void D_801A3B98(void);
void D_801A576C(void);
s32 D_801A5914(void);
void D_801A5A34(void);
void D_801A590C(void);
void D_801AC924(void);
s16 D_801ACC04(void);
void D_801ACDE0(Descriptor15Frame *frame);
void D_801ACB04(void);
void D_801A9288(void);
void D_801A9C48(Descriptor15Frame *frame);

/* === Overlay transfer === */

/* Invalidate the text and data ranges, copy the ROM span and clear any BSS. */
#define LOAD_OVERLAY(name) { \
    os_inval_icache(name##_icache_text_start, name##_icache_data_start - name##_icache_text_start); \
    os_inval_dcache(name##_dcache_data_start, name##_dcache_bss_start - name##_dcache_data_start); \
    func_0002de50((u32)name##_rom_start, name##_dma_text_start, \
                  (u32)name##_rom_end - (u32)name##_rom_start); \
    if (&name##_bss_start[0] != &name##_bss_end[0]) { \
        func_80093380(name##_bss_start, name##_bss_end - name##_bss_start); \
    } \
}

/* === Initial scene records and replacement requests === */

/* Return the state 1 scene record without running a callback. */
void *boot_scene_get_state_1(void) {
    return D_8018FAE4;
}

/* Pass -1 to D_80198080 before requesting replacement with state 14. */
void boot_scene_request_state_14(void) {
    D_80198080(-1);
    g_state_slot_status = 0x800E;
}

/* Return the scene record for slot state 21. */
void *boot_scene_get_state_21(void) {
    return D_8018FAF8;
}

/* Pass 0x29 to D_80198080 and replace the current state with 20. */
void boot_scene_request_state_20(void) {
    D_80198080(0x29);
    g_state_slot_status = 0x8014;
}

/* Return the scene record selected by state 14. */
void *boot_scene_get_state_14(void) {
    return D_8018FB0C;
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
        func_801D0A8C();
    } else if (g_battle_clash_descriptor.flags & 0x40) {
        /*
         * stage_prepare_battle_clash sets 0x40 for second_index >= 256.
         * A nonzero D_80197B60 or descriptor bit 0x08 already took priority.
         */
        LOAD_OVERLAY(cold_23a3a0);
        func_801D14E8();
    }
    /* Even a clash with neither optional trigger loads this pair in order. */
    LOAD_OVERLAY(cold_213b10);
    LOAD_OVERLAY(cold_22a280);
    func_801D0840();
    func_801AFC0C(0);
    /* Set absolute lookat, hilite, matrix, slot 3, slot 4 and command counts. */
    func_80073164(0, 16, 16, 0x200, 16, 0x800, 0x1900);
    func_8007337C();
}

/* Set the boot resource byte to 1 and discard the D_801C8864 result. */
void func_0004d88c(void) {
    func_0000377C();
    D_801C8864();
}

/* Forward arg to D_801C889C after the empty func_00042714 hook. */
void func_0004d8b0(s32 arg) {
    func_00042714();
    D_801C889C(arg);
}

/* Call D_801B00B0 unconditionally, also used during battle cleanup. */
void func_0004d8dc(void) {
    D_801B00B0();
}

/* === State 4 reset and story routing === */

/*
 * Reset shared state before returning the state 4 record. This clears
 * D_801936E0 and D_80196AEC, which gate the extra panel input call.
 * D_801936E0 also selects the scene record for state 6.
 */
void *boot_scene_get_state_4(void) {
    func_00049510();
    return D_8018FB20;
}

/* Forward to D_8019B2E0 without writing a scene request here. */
void func_0004d91c(void) {
    D_8019B2E0();
}

/*
 * Decode one D_8019BCEC result. Result 1 starts story dispatch, 2 replaces
 * the current scene, 3 pushes a fixed child and 4 alternates children.
 * Other results leave the request untouched here.
 */
void boot_scene_route_story_and_state_requests(void) {
    switch (D_8019BCEC()) {
        case 1:
            /*
             * Start with mask 1 and publish the story request after freeing
             * the programs. The return from func_0004813c is discarded.
             */
            story_event_reset_context();
            story_event_reload_programs();
            func_0004813c(1);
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

/* Delegate to D_8019D548 with no local state test. */
void func_0004da40(void) {
    D_8019D548();
}

/* Delegate to D_8019B6D8 with no local state test. */
void func_0004da5c(void) {
    D_8019B6D8();
}

/* === State 12 record and the three way overlay selector === */

/* Return the state 12 scene record. */
void *boot_scene_get_state_12(void) {
    return D_8018FB38;
}

/*
 * Load 213b10 followed by 23b220 and pass the current selector to
 * func_801EE3C8. Loading leaves the selector unchanged here.
 */
void boot_scene_load_overlay_pair_213b10_23b220(void)
{
    LOAD_OVERLAY(cold_213b10);
    LOAD_OVERLAY(cold_23b220);
    func_801E6FB0();
    func_801EE3C8(D_8018FB4C);
    /* Use absolute frame counts with 0x240 slot 4 entries and 0x2000 commands. */
    func_80073164(0, 1, 1, 0x80, 1, 0x240, 0x2000);
    func_8007337C();
}

/* Set the resource byte and request a pop only for signed results 1 and 2. */
void boot_scene_pop_on_result_1_or_2(void) {
    s32 state;
    func_0000377C();
    state = D_801EE5E0();
    if (state < 3) {
        if (state > 0) {
            g_state_slot_status = 0xFFFE;
        }
    }
}

/* Pass the complete FbSet241 frame to D_801EE718. */
void func_0004dc04(FbSet241 *frame) {
    D_801EE718(frame);
}

/* Call D_801EE480 before cycling the next overlay argument through 0, 1, 2. */
void boot_scene_advance_three_way_selector(void) {
    D_801EE480();
    D_8018FB4C = (D_8018FB4C + 1) % 3;
}

/* === State 9 record and cached ROM bit test === */

/*
 * Return the state 9 scene record. The following gates read bit 0 of
 * the word cached by story_event_read_masked_rom_word.
 */
void *boot_scene_get_state_9(void) {
    return D_8018FB50;
}

/* Call D_801A1A0C only with the cached bit clear. */
void func_0004dc80(void) {
    if (!story_event_read_masked_rom_word(1)) {
        D_801A1A0C();
    }
}

/*
 * Replace with state 10 if bit 0 is set. Only a clear bit polls D_801A1B54,
 * whose nonzero result requests the same replacement.
 */
void boot_scene_check_state_10_request(void) {
    if (story_event_read_masked_rom_word(1) || D_801A1B54()) {
        g_state_slot_status = 0x800A;
    }
}

/* Forward arg to D_801A1FAC only with the cached bit clear. */
void func_0004dce8(s32 arg) {
    if (!story_event_read_masked_rom_word(1)) {
        D_801A1FAC(arg);
    }
}

/* Call D_801A1AD4 only with the cached bit clear. */
void func_0004dd20(void) {
    if (!story_event_read_masked_rom_word(1)) {
        D_801A1AD4();
    }
}

/* === State 10 record and return to state 4 === */

/* Return the state 10 scene record. */
void *boot_scene_get_state_10(void) {
    return D_8018FB64;
}

/* Forward directly to D_801A39F0. */
void func_0004dd58(void) {
    D_801A39F0();
}

/* A nonzero D_801A3C80 result requests state 4 in the current slot. */
void boot_scene_check_state_4_request(void) {
    if (D_801A3C80()) {
        g_state_slot_status = 0x8004;
    }
}

/* Forward directly to D_801A40CC. */
void func_0004dda0(void) {
    D_801A40CC();
}

/* Forward directly to D_801A3B98. */
void func_0004ddbc(void) {
    D_801A3B98();
}

/* === Scene records and callbacks for later requests === */

/* Return the state 16 scene record. */
void *boot_scene_get_state_16(void) {
    return D_8018FB78;
}

/* Forward directly to D_801A576C. */
void func_0004dde4(void) {
    D_801A576C();
}

/* Discard the signed result from D_801A5914. */
void func_0004de00(void) {
    D_801A5914();
}

/* Forward directly to D_801A5A34. */
void func_0004de1c(void) {
    D_801A5A34();
}

/* Forward directly to D_801A590C. */
void func_0004de38(void) {
    D_801A590C();
}

/* Return the state 17 scene record. */
void *boot_scene_get_state_17(void) {
    return D_8018FB8C;
}

/* Forward directly to D_801AC924. */
void func_0004de60(void) {
    D_801AC924();
}

/* Only the signed halfword result -1 requests a pop. */
void boot_scene_pop_on_negative_one(void) {
    if (D_801ACC04() == -1) {
        g_state_slot_status = 0xFFFE;
    }
}

/* Pass the descriptor 15 frame through to D_801ACDE0. */
void func_0004deb4(Descriptor15Frame *frame) {
    D_801ACDE0(frame);
}

/*
 * Call D_801ACB04 and start story dispatch with mask 1. This path omits
 * the explicit story_event_reset_context call used by result 1 above.
 * The next scene comes from D_8018F1A2 after the programs are released.
 */
void boot_scene_restart_story_dispatch(void) {
    D_801ACB04();
    story_event_reload_programs();
    func_0004813c(1);
    story_event_free_programs();
    g_state_slot_status = D_8018F1A2;
}

/* Set the boot resource byte to 1 after D_801A9288 returns. */
void func_0004df14(void) {
    D_801A9288();
    func_0000377C();
}

/* Pass the descriptor 15 frame through to D_801A9C48. */
void func_0004df38(Descriptor15Frame *frame) {
    D_801A9C48(frame);
}

/* Return the state 18 record requested by routing result 2. */
void *boot_scene_get_state_18(void) {
    return D_8018FBA0;
}
