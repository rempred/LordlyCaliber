/*
 * Battle and cutscene launch, input routing and resource lifetime
 *
 * Story opcode 0x10 writes adjacent halfwords. D_8018F1A0 holds the scene
 * operand with any flag adjustments and D_8018F1A2 holds boot request
 * 0x8002. When adding scenes, check both the 14 bit index used to fill
 * Func0004ED60Launch and the 12 bit index passed to the script loader.
 *
 * For stage contact, func_0010A128 tests both an outer search circle and
 * a strict distance below D_801F3A38 / 2 from the player unit before it
 * can set pending mask 0x10 on both units. Change contact range there.
 * stage_map_update_clash_dialog calls stage_prepare_battle_clash before
 * checking for dialog completion. That builder records terrain, hour and
 * per side data, including the result of stage_check_active_legion_support.
 * The optional overlay here depends on descriptor flags and D_80197B60.
 */

#include "common/bcopy.h"
#include "game/cutscene_launch_buffers.h"
#include "game/boot_scene_record.h"
#include "common/types.h"
#include "game/battle_clash.h"
#include "game/boot_mode_message_fields.h"
#include "game/cutscene_audio_envelope.h"
#include "game/cutscene_panels.h"
#include "game/launch_config.h"
#include "game/ovl14_scene.h"
#include "game/resource_arena.h"

enum {
    BASE_RDRAM_END = (1U << 31) + 4 * 1024 * 1024,
    LAUNCH_COMMAND = 1U << 31
};

void *D_8018FC00 = 0;
u16 *volatile D_8018FC04 = 0;
u16 *D_8018FC08 = 0;
u16 *D_8018FC0C = 0;
CutsceneFadeState *g_cutscene_fade_state = 0;
void *D_8018FC14 = 0;
u8 D_8018FC18 = 0;
u8 D_8018FC19 = 0;
static BootSceneRecord D_8018FC1C;
static BootSceneRecord D_8018FC30;
extern u8 D_80243DB0[];
static BootSceneRecord D_8018FC44;
extern struct { u8 pad[4]; u16 state; } *D_800C4BBC;
extern u16 D_80197B60;
/* These are separate linker boundaries even where their addresses coincide.
 * The original loader subtracts boundaries and conditionally clears each BSS. */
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
extern u16 D_800E9C0C;
static u16 D_80190F30;
extern u16 D_8018F1A0;
extern u8 D_8022A999;
extern u8 D_8022A980;
extern u8 *D_80197AF0;
extern unsigned short D_800C4C26;
extern u16 D_800E8100;
extern u16 D_800E79B0;
extern u8 D_8022A998;
extern void *D_8018F1A4;
extern u16 D_800E9C0A[];
extern u16 g_state_slot_status;
extern u16 D_8018F1A2;

void func_00001314(void);
void func_0002DEEC(void);
void os_inval_icache(void *, s32);
void os_inval_dcache(void *, s32);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void battle_build_side_one_squad_from_template(void);
void func_0023B048(void);
void battle_install_overlay_callbacks(void);
void battle_scene_init(s32);
void *resource_alloc(u32);
void battle_install_default_callbacks(void);
void cutscene_dispatch_scene_request(s32 a, s32 b);
s32 func_00067fa8(void);
s32 event_flag_test(s16 flag);
s32 cutscene_script_is_missing_or_nested(void);
void cutscene_script_load_input_continuation(void);
void event_flag_set(s32 flag, s32 value);
s32 story_event_read_masked_rom_word(s32 mask);
u8 cutscene_get_dispatch_state_byte(void);
void func_0000377C(void);
s32 battle_call_callback_f0(void);
void func_00208EB0(void);
void func_00208D80(void);
void battle_dispatch_frame_address(s32 arg);
void cutscene_audio_envelope_clear(void);
void *resource_free(void *p);
void battle_scene_teardown(void);
void func_00019e10(void);
void panel_list_clear(void);
void story_event_reload_programs(void);
int story_event_resume_dispatch(void);
void story_event_free_programs(void);
void boot_resource_global_handle_release(void);
void func_0004f1bc(void);
void func_00051e10(void);
void func_00003798(void);
void func_0004ef60(void);
void boot_resource_global_handle_slot_record_prepare(void);
void func_00051cc0(void);
void func_0025FBE0(void);
void func_0025FC48(void);
u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);

void story_event_resume_and_request_scene(void);
static void func_0004ebcc(s32 flags);
static void func_0004ec3c(void);
void cutscene_release_descriptor_12_if_active(void);

/* Invalidate both cache ranges before DMA and clear the loaded overlay's BSS. */
#define LOAD_OVERLAY(name) { \
    os_inval_icache(name##_icache_text_start, name##_icache_data_start - name##_icache_text_start); \
    os_inval_dcache(name##_dcache_data_start, name##_dcache_bss_start - name##_dcache_data_start); \
    func_0002de50((u32)name##_rom_start, name##_dma_text_start, \
                  (u32)name##_rom_end - (u32)name##_rom_start); \
    if (&name##_bss_start[0] != &name##_bss_end[0]) { \
        bzero(name##_bss_start, name##_bss_end - name##_bss_start); \
    } \
}

static const u32 s_padding_80190C58[2] = { 0 };
/* Three separate unsigned conversion corrections used by the texture code. */
const double D_80190C60 = 4294967296.0;
const double D_80190C68 = 4294967296.0;
const double D_80190C70 = 4294967296.0;
static const u32 s_padding_80190C78[2] = { 0 };
static const Func0004ED60Launch D_80190C80 = { -2, -2, -2, -2 };

const u16 D_80190C88[][4] = {
    { 0x0000, 0x94D3, 0x42CD, 0x1085 },
    { 0x0000, 0xA411, 0x9AD3, 0x6047 },
    { 0x0000, 0x9455, 0x4C5D, 0x1307 },
};
const u16 D_80190CA0[][4] = {
    { 0x0000, 0x18C7, 0x94A5, 0xFFFF },
    { 0x0000, 0x0001, 0x2109, 0x39CF },
    { 0x0000, 0x39CF, 0x1085, 0x0001 },
    { 0x0000, 0x5A17, 0xCEF3, 0xF7BD },
};
const u16 D_80190CC0[][4] = {
    { 0x0000, 0x5A17, 0xAE27, 0xEFF3 },
    { 0x0000, 0x9455, 0x53E1, 0x11B3 },
    { 0x0000, 0x0000, 0x0000, 0x0000 },
    { 0x0000, 0x0001, 0x7BDF, 0xFFFF },
    { 0x0000, 0x0001, 0x2109, 0x39CF },
    { 0x0000, 0x0001, 0x7BDF, 0xDEF7 },
};
const u16 D_80190CF0[][4] = {
    { 0x0000, 0x838D, 0x5207, 0x3947 },
    { 0x0000, 0x7B55, 0x42CD, 0x1085 },
};
const char D_80190D00[40] = "string_dsp(): \220\247\214\344\225\266\216\232\203G\203\211\201[(%s)\n";

/* === Scene records and current slot === */

/* Return the state 13 record without resetting the resource arena. */
void *boot_scene_get_state_13(void) {
    return &D_8018FC1C;
}

/*
 * Release shared resources and reset the fade pointer and arena before
 * returning the state 2 scene record.
 */
void *boot_scene_get_state_2(void) {
    g_cutscene_fade_state = 0;
    func_0004ebcc(1);
    func_00001314();
    /* The arena extends from D_80243DB0 up to the end of base RDRAM. */
    resource_arena_init(D_80243DB0, BASE_RDRAM_END - (u32)D_80243DB0);
    func_0002DEEC();
    return &D_8018FC30;
}

/* Apply the same resource setup as state 2 and return the state 8 record. */
void *boot_scene_get_state_8(void) {
    g_cutscene_fade_state = 0;
    func_0004ebcc(1);
    func_00001314();
    resource_arena_init(D_80243DB0, BASE_RDRAM_END - (u32)D_80243DB0);
    func_0002DEEC();
    return &D_8018FC44;
}

/* Change an existing state 13 slot in place. This does not push a child. */
void boot_scene_replace_state_13_with_2(void) {
    if (D_800C4BBC != 0 && D_800C4BBC->state == 13) {
        D_800C4BBC->state = 2;
    }
}

/* Restore the saved halfword used for dialogue tick and delay calculations. */
void cutscene_restore_dialogue_tick_step(void) {
    D_800E9C0C = D_80190F30;
}

/* === Launch selection === */

/*
 * Save the dialogue step, resolve optional clash setup and read launch
 * overrides for either route. A zero request or bit 0x8000 loads the
 * battle pair. All other requests go to the script loader.
 */
void cutscene_prepare_battle_or_script_launch(void)
{
    Func0004ED60Launch launch;
    u16 *request;
    D_8022A999 = 0;
    D_80190F30 = D_800E9C0C;
    /*
     * Story selectors 0xFB and 0xE6 can write the descriptor flags and
     * D_80197B60 respectively. Either test here takes priority over 0x40.
     * In battle_build_side_one_squad_from_template a nonzero D_80197B60
     * overrides the record index with its low 15 bits, so even 0x8000
     * takes this branch and selects index zero in that builder.
     */
    if ((g_battle_clash_descriptor.flags & 8) || D_80197B60 != 0) {
        LOAD_OVERLAY(cold_23a3a0);
        battle_build_side_one_squad_from_template();
    } else if (g_battle_clash_descriptor.flags & 0x40) {
        /* The stage builder sets this bit for a second index of at least 256. */
        LOAD_OVERLAY(cold_23a3a0);
        func_0023B048();
    }
    /* Scan on both routes. Only terminal_class always replaces its default. */
    launch = D_80190C80;
    cutscene_read_launch_config(D_8018F1A0 & 0x3FFF, &launch);
    /* The optional buffer holds two consecutive 0x12C00 byte copies. */
    if (launch.field_6 == 1) D_80197AF0 = resource_alloc(0x25800);
    else D_80197AF0 = 0;
    battle_install_default_callbacks();
    request = &D_8018F1A0;
    if ((*request & 0x8000) || *request == 0) {
        D_8018FC19 = 2;
        LOAD_OVERLAY(cold_213b10);
        LOAD_OVERLAY(cold_22a280);
        /* Consume the scene operand only after loading both overlays. */
        *request = 0;
        battle_install_overlay_callbacks();
        battle_scene_init(0);
        /* Absolute frame counts end with 0x800 slot 4 entries and 0x1900 commands. */
        func_00003564(0, 16, 16, 0x200, 16, 0x800, 0x1900);
        /* The update loop uses 0xFF to select the battle callback. */
        D_8022A980 = 0xFF;
    } else {
        func_00003564(0, 8, 8, 0x400, 8, 0x800, 0x2400);
        /*
         * func_00282F58 tests bit 0x4000 separately and passes only
         * the low 12 bits to func_002827EC.
         */
        func_00282F58();
    }
}

/*
 * Clear the request before rebuilding both buffers. cutscene_dispatch_scene_request receives
 * -5 and the low 12 bits read back after resource and frame setup.
 */
void cutscene_prepare_paired_buffers(void) {
    u16 *request = &D_8018F1A0;
    *request = 0;
    func_0004ec3c();
    func_00003564(0, 8, 8, 0x80, 8, 0x80, 0x2800);
    cutscene_dispatch_scene_request(-5, *request & 0xFFF);
}

/*
 * Clear the descriptor 12 latch, call func_00067fa8 and write the
 * replacement code for state 13. This path skips the explicit call
 * to cutscene_release_descriptor_12_if_active.
 */
void boot_scene_request_state_13(void)
{
    D_8018FC18 = 0;
    func_00067fa8();
    D_800C4C26 = 0x800D;
}

/* Empty scene hook. */
void func_0004e82c(void)
{
}

/* === Input checks and callback results === */

/*
 * Update audio first, test script input, then dispatch by the byte at
 * D_8022A980. func_00283DF0 returns zero only with a current stream and
 * no saved stream. Each accepted input calls func_00286524, which loads
 * script selector 2 with argument 1.
 */
void cutscene_update_input_and_battle_dispatch(void)
{
    s32 state;
    cutscene_audio_envelope_update();
    /* Only a new 0x1000 press with event 0xB3 set can set event 0xB4 here. */
    if (event_flag_test(0xB3) == 1 && (u8)cutscene_script_is_missing_or_nested() != 1 &&
        (D_800E8100 & 0x1000) && D_8022A998 != 1) {
        cutscene_script_load_input_continuation();
        D_8022A999 = 1;
        event_flag_set(0xB4, 1);
    }
    /*
     * Recheck the stream independently after the first input path.
     * A saved panel and cursor pointer enables the 0x4000 press test.
     */
    if (D_8018F1A4) {
        if ((u8)cutscene_script_is_missing_or_nested() != 1 && (D_800E8100 & 0x4000) && D_8022A998 != 1) {
            cutscene_script_load_input_continuation();
            D_8022A999 = 1;
        }
    } else if ((u8)cutscene_script_is_missing_or_nested() != 1) {
        /*
         * With no saved panel pointer, require all four held low bits and
         * cached ROM bit 0x40. This path skips the D_8022A998 test and
         * makes no explicit write to D_8022A999 or event 0xB4.
         */
        if (D_800E79B0 & 8) {
            if (D_800E79B0 & 4) {
                if (D_800E79B0 & 2) {
                    if (D_800E79B0 & 1) {
                        if (story_event_read_masked_rom_word(0x40) == 0x40) cutscene_script_load_input_continuation();
                    }
                }
            }
        }
    }
    /* Only the 0xFF path interprets battle_call_callback_f0 results. */
    if (cutscene_get_dispatch_state_byte() == 0xFF) {
        func_0000377C();
        state = battle_call_callback_f0();
        /*
         * Zero leaves the request alone. Codes 6 and 2 request replacements,
         * 5 resumes the story and other nonzero codes invoke the script loader.
         */
        if (state != 0) {
            if (state == 6) D_800C4C26 = 0x8006;
            else if (state != 5) {
                if (state == 2) D_800C4C26 = 0x8002;
                else func_00282F58();
            } else story_event_resume_and_request_scene();
        }
    } else {
        func_00208EB0();
        func_00208D80();
    }
}

/* Forward arg to battle_dispatch_frame_address only when cutscene_get_dispatch_state_byte returns 0xFF. */
void func_0004ea20(s32 arg) {
    if (cutscene_get_dispatch_state_byte() == 0xFF) {
        battle_dispatch_frame_address(arg);
    }
}

/* === Launch cleanup and story continuation === */

/*
 * Release the launch buffer, restore dialogue timing and retire any active
 * descriptor 12. Convert a current state 13 slot to 2 and free any fade
 * state. The pointer to the freed fade state is left unchanged here.
 */
void battle_and_cutscene_release_launch_resources(void) {
    resource_free(D_80197AF0);
    /* Index 1 addresses the saved step's destination at D_800E9C0C. */
    D_800E9C0A[1] = D_80190F30;
    cutscene_audio_envelope_clear();
    /* The battle pair sets D_8018FC19 to 2. Any nonzero mode takes this call. */
    if (D_8018FC19 != 0) {
        battle_scene_teardown();
    }
    cutscene_release_descriptor_12_if_active();
    if (D_800C4BBC != 0 && D_800C4BBC->state == 13) {
        D_800C4BBC->state = 2;
    }
    func_00208D80();
    if (g_cutscene_fade_state != 0) {
        resource_free(g_cutscene_fade_state);
    }
}

/*
 * Run the alternate cleanup, reenable the existing panel list and apply
 * the same slot correction and conditional fade release.
 */
void cutscene_cleanup_and_enable_panels(void) {
    cutscene_audio_envelope_clear();
    func_00019e10();
    panel_list_clear();
    /* Clearing +0xD2 lets input, drawing and the motion tick proceed. */
    g_panel_list->fieldD2 = 0;
    if (D_800C4BBC != 0 && D_800C4BBC->state == 13) {
        D_800C4BBC->state = 2;
    }
    if (g_cutscene_fade_state != 0) {
        resource_free(g_cutscene_fade_state);
    }
}

/* Return 1 only for state 2 with mode zero. The current slot must exist. */
int cutscene_is_state_2_mode_zero(void)
{
    if (D_800C4BBC->state == 2 && !D_8018FC19) {
        return 1;
    }
    return 0;
}

/*
 * Reload and resume the saved story position. Resume advances past a
 * pending instruction once. Publish the resulting scene request after
 * freeing the programs, ignoring the dispatch return value.
 */
void story_event_resume_and_request_scene(void) {
    story_event_reload_programs();
    story_event_resume_dispatch();
    story_event_free_programs();
    g_state_slot_status = D_8018F1A2;
}

/* === Shared text resources and paired buffers === */

/* Release the boot handle, text pool and panels. Bit 0 also calls func_00003798. */
static void func_0004ebcc(s32 flags) {
    boot_resource_global_handle_release();
    func_0004f1bc();
    func_00051e10();
    if (flags & 1) {
        func_00003798();
    }
}

/* Prepare the 0x100 node text pool, boot handle slot and shared panel list. */
void cutscene_prepare_text_and_panels(void) {
    func_0004ef60();
    boot_resource_global_handle_slot_record_prepare();
    func_00051cc0();
}

/*
 * Drop the shared resources, allocate two blocks and rebuild text and panels.
 * D_8018FC08 and D_8018FC0C retain the original allocation addresses.
 */
static void func_0004ec3c(void)
{
    u16 *first, *second;
    /* Keep the allocation slot address across the second allocation. */
    u16 **allocation = (u16 **)(u32)&D_8018FC08;
    u32 offset;
    boot_resource_global_handle_release();
    func_0004f1bc();
    func_00051e10();
    /* Allow 0x40 bytes of padding in each block for the adjustment below. */
    *allocation = resource_alloc(0x96040);
    second = resource_alloc(0x96040);
    D_8018FC0C = second;
    first = *allocation;
    /* Both the allocation and its aligned address are written to each active slot. */
    D_8018FC04 = second;
    *(void *volatile *)&D_8018FC00 = first;
    /*
     * Advance to the next 64 byte boundary, even for an aligned base.
     * Divide the byte adjustment by two because both pointers index u16.
     */
    offset = (u32)first & 63;
    *(void *volatile *)&D_8018FC00 = first + ((64 - offset) / 2);
    offset = (u32)second & 63;
    D_8018FC04 = second + ((64 - offset) / 2);
    func_0004ef60();
    boot_resource_global_handle_slot_record_prepare();
    func_00051cc0();
}

/* === Descriptor 12 lifetime === */

/* Initialize on a clear latch and leave it set across repeated calls. */
void cutscene_init_descriptor_12_once(void)
{
    if (D_8018FC18 == 0) {
        func_0025FBE0();
    }
    D_8018FC18 = 1;
}

/* Release only when latched and clear the latch on either path. */
void cutscene_release_descriptor_12_if_active(void)
{
    if (D_8018FC18 != 0) {
        func_0025FC48();
    }
    D_8018FC18 = 0;
}

/* === Launch resource decoding === */

/*
 * Use selector as a word index in resource 0x019A8804. Update the caller's
 * four signed halfwords from the decoded trailer and command stream.
 * Read results through launch. The return is the cast result of freeing
 * the decoded buffer.
 */
s32 cutscene_read_launch_config(s32 selector, Func0004ED60Launch *launch)
{
    u32 *buffer;
    u32 flags;
    u32 resource;
    u32 *decoded;
    s32 word_count;
    u32 unused[2];

    flags = 0;
    buffer = resource_alloc_tree_scan(resource_read_header_size(0x019A8804));
    resource_dma_read(buffer, 0x019A8804);
    /* Scale the index once to form a byte address in the resource directory. */
    selector *= sizeof(*buffer);
    selector += (u32)buffer;
    resource = *(u32 *)selector;
    resource_free(buffer);

    buffer = resource_alloc_tree_scan(resource_read_header_size(resource));
    resource_dma_read(buffer, resource);
    /* Reuse selector for the decoded byte count, then for word values and indices. */
    selector = (s32)func_0000ABE0((const u8 *)buffer);
    decoded = resource_alloc_tree_scan(selector);
    boot_lzss_decompress((u8 *)decoded, (const u8 *)buffer);
    resource_free(buffer);

    /*
     * Supply at least one complete word. The trailer is read before
     * the loop's positive count check. Only a high byte of 0xFF keeps
     * the low byte as terminal_class. All other trailers give zero.
     */
    word_count = selector / 4;
    selector = decoded[word_count - 1];
    if ((selector & 0xFF000000) == 0xFF000000) {
        selector &= 0xFF;
    } else {
        selector = 0;
    }
    launch->terminal_class = selector;

    selector = 0;
    if (word_count > 0) {
        do {
            /* Command 8 enables the optional 0x25800 byte allocation. */
            if (decoded[selector] == (LAUNCH_COMMAND | 8)) {
                flags |= 4;
                launch->field_6 = 1;
            }
            /*
             * Commands 7 and 6 each require a following word. Assignment
             * keeps its low halfword in field_4 or environment.
             */
            if (decoded[selector] == (LAUNCH_COMMAND | 7)) {
                flags |= 2;
                launch->field_4 = decoded[selector + 1];
            }
            if (decoded[selector] == (LAUNCH_COMMAND | 6)) {
                flags |= 1;
                launch->environment = decoded[selector + 1];
            }
            /*
             * Equality matters. Command 8 stops the scan only if neither
             * 6 nor 7 has been seen. Command 1 always stops it.
             */
            if ((flags == 4) || (decoded[selector] == (LAUNCH_COMMAND | 1))) {
                break;
            }
            /* Advance one word, so even a parameter can match a command. */
            selector++;
        } while (selector < word_count);
    }
    return (s32)resource_free(decoded);
}

static BootSceneRecord D_8018FC1C = {
    cutscene_prepare_battle_or_script_launch, cutscene_update_input_and_battle_dispatch,
    (BootSceneDraw)func_0004ea20, battle_and_cutscene_release_launch_resources, 0x40007C14
};

static BootSceneRecord D_8018FC30 = {
    boot_scene_request_state_13, 0,
    0, 0, 0x4001
};

static BootSceneRecord D_8018FC44 = {
    cutscene_prepare_paired_buffers, func_0004e82c,
    0, cutscene_cleanup_and_enable_panels, 0x40004000
};
static u32 sLaunchPadding[2] = { 0 };
static CombatDrawCommand sEmptyDisplayList[] = { { 0xDF000000, 0 } };
