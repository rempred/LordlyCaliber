/*
 * Descriptor 14 scene slots and the return paths to story or battle.
 * cutscene_dispatch_scene_request selects overlays and a slot initializer.
 * Each initializer installs a SceneFuncs trio in D_800E7A44 and clears a
 * 0x5C byte workspace. Callbacks use the current slot globals. Only the
 * fade initializer saves its incoming ID in the workspace.
 *
 * When changing a script trailer, check the overlay pair, scene mode and
 * exit callback together. D_8022A980 holds dispatch status, D_8022A981
 * selects a battle variant and D_8022A998 requests slot exit. A script can
 * change the last byte while a callback is running. The order of the VM
 * pass and the exit check determines which update consumes the request.
 */
#include "common/types.h"
#include "game/boot_mode_message_fields.h"
#include "game/boot_state_slot_callbacks.h"
#include "game/chapter_card.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/loader_scene.h"
#include "game/ovl14_scene.h"
#include "game/ovl14_slot_callbacks.h"
#include "game/resource_dispatcher.h"

typedef struct {
    s32 w[0x58 / 4];
} Blk58;

/* View of the shared fade bytes written by cutscene_fade_start. */
typedef struct {
    s16 remaining, duration;
    u8 red, green, blue, state;
    u8 alpha, target, start;
} SceneFade;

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
extern u8 D_8022A980;
extern void *D_800E7A54;
extern u8 D_800E7A32;
extern u8 D_800E7A33;
extern u8 D_800E91D0[];
extern u8 D_8022A998;
extern u8 D_8022A7D0[];
extern u8 D_8022A99A;
extern const u8 data_002867A0[];
extern void *D_8018F1A4;
extern u16 D_800C4C26;
extern s8 D_801CFC70;
extern u8 D_8022A981;
extern Blk58 D_8022A720;
extern u8 *g_cutscene_fade_state;
extern s16 D_800E7A36;
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;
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
extern u8 resource_80225C08[];
extern u8 resource_80225F40[];
extern u8 resource_80226324[];
extern u8 resource_8022643C[];
extern u16 D_8018F1A0;
extern u8 D_8022A7F0;

void os_inval_icache(void *, s32);
void os_inval_dcache(void *, s32);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void memset_00023780(void *buffer, int bytes);
void battle_install_overlay_callbacks(void);
u8 cutscene_get_dispatch_state_byte(void);
void cutscene_camera_free_transform(void);
void battle_dispatch_state_selector(int selector);
int battle_call_callback_f0(void);
void story_event_reload_programs(void);
int story_event_resume_dispatch(void);
void story_event_free_programs(void);
void func_0025FE4C(void);
void func_0029C9DC(void);
void func_002A0680(void);
void func_002AEFB8(void);
void func_00019e10(void);
void story_event_resume_and_request_scene(void);
void bzero(void *buffer, s32 size);
void cutscene_script_timer_tick(void);
s32 func_00284288(void);
void cutscene_panel_update_active(void);
void cutscene_panel_scene_update_cursor(void);
void cutscene_panel_bounds_update(void);
u8 func_00042c30(void);
void func_00290D50(void);
s32 D_8023E050(void);
void D_8023C9EC(void);
void cutscene_release_descriptor_12_if_active(void);
void battle_install_default_callbacks(void);
void func_00008A74(s16 a, s16 b, s16 c, s16 d);
void *resource_free(void *pointer);
void cutscene_set_scene_mode(signed char);
s32 func_00283E14(s32);
int func_80076F5C(unsigned short, void *, short, short, short, short, unsigned short);
void func_8024026C(void);
void func_00208D80(void);
void func_00050614(void);

void cutscene_fade_slot_update(int slot);
void cutscene_fade_slot_draw(int slot);

/* === Display list helpers === */
#define SCENE_PIPE_SYNC() { \
    CombatDrawCommand *sync = gTitleCardDisplayListCursor++; \
    sync->first = 0xE7000000; \
    sync->second = 0; \
}

/* Bracket the scissor command with pipe syncs and advance past all three commands. */
#define SCENE_CLIP_END(command, lowerRight) { \
    gTitleCardDisplayListCursor = (command) + 1; \
    (command)[0].first = 0xE7000000; \
    (command)[0].second = 0; \
    gTitleCardDisplayListCursor = (command) + 2; \
    (command)[1].first = 0xED000000; \
    (command)[1].second = (lowerRight); \
    gTitleCardDisplayListCursor = (command) + 3; \
    (command)[2].first = 0xE7000000; \
    (command)[2].second = 0; \
}

/* === Battle handoff and actor scenes === */
/*
 * Resume battle only while dispatch status is 0xD7. Release the cutscene
 * resources before loading the two battle overlays. Run selector 2 and the
 * battle callback, then resume the story with its programs loaded.
 */
void cutscene_resume_battle_if_state_d7(void)
{
    if ((u8)(cutscene_get_dispatch_state_byte() ^ 0xD7) == 0) {
        cutscene_camera_free_transform();
        func_0029DA44(0);
        /* Invalidate each overlay's cache ranges, copy its ROM span and clear any BSS. */
        os_inval_icache(cold_213b10_icache_text_start, cold_213b10_icache_data_start - cold_213b10_icache_text_start);
        os_inval_dcache(cold_213b10_dcache_data_start, cold_213b10_dcache_bss_start - cold_213b10_dcache_data_start);
        func_0002de50((u32)cold_213b10_rom_start, cold_213b10_dma_text_start,
            (u32)cold_213b10_rom_end - (u32)cold_213b10_rom_start);
        if ((u8 *)cold_213b10_bss_start != cold_213b10_bss_end) {
            memset_00023780(cold_213b10_bss_start, cold_213b10_bss_end - cold_213b10_bss_start);
        }
        os_inval_icache(cold_22a280_icache_text_start, cold_22a280_icache_data_start - cold_22a280_icache_text_start);
        os_inval_dcache(cold_22a280_dcache_data_start, cold_22a280_dcache_bss_start - cold_22a280_dcache_data_start);
        func_0002de50((u32)cold_22a280_rom_start, cold_22a280_dma_text_start,
            (u32)cold_22a280_rom_end - (u32)cold_22a280_rom_start);
        if ((u8 *)cold_22a280_bss_start != cold_22a280_bss_end) {
            memset_00023780(cold_22a280_bss_start, cold_22a280_bss_end - cold_22a280_bss_start);
        }
        battle_install_overlay_callbacks();
        battle_scene_reset_actor_actions(0);
        func_80073164(0, 16, 16, 0x200, 16, 0x800, 0x1900);
        battle_dispatch_state_selector(2);
        battle_call_callback_f0();
        story_event_reload_programs();
        story_event_resume_dispatch();
        story_event_free_programs();
        /* At 0xFF the input dispatcher checks battle callback results again. */
        D_8022A980 = 0xFF;
    }
}

/* Install the actor callbacks and initialize the scene in the selected overlays. */
void cutscene_actor_scene_slot_init(int slot)
{
    D_800E7A44.update = cutscene_actor_scene_slot_update;
    D_800E7A44.draw = cutscene_actor_scene_slot_draw;
    D_800E7A44.exit = cutscene_actor_scene_slot_exit;
    D_800E7A44.size = 0x5C;
    D_800E7A54 = 0;
    /* Keep prior slot flags. Other scene initializers also set masks 9 and 1. */
    D_800E7A32 |= 9;
    D_800E7A33 |= 1;
    memset_00023780(D_800E91D0, 0x5C);
    func_0025FE4C();
    func_0029C9DC();
}

/*
 * Run the actor and script update before sampling the exit byte.
 * An exit requested by opcode 0x7D can therefore be consumed on this pass.
 * The panel update still runs after the slot has been marked for exit.
 */
void cutscene_actor_scene_slot_update(int slot)
{
    func_002A0680();
    if (D_8022A998 == 1) {
        u8 *flags = &D_800E7A32;
        D_8022A998 = 0;
        /* The boot slot loop checks mask 2 to invoke exit processing. */
        *flags |= 2;
    }
    func_002A6E50();
}

/* Draw the actor scene with its viewport and fixed scissor rectangle. */
void cutscene_actor_scene_slot_draw(int slot)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_8022A7D0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000060, 0x004FC360);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_002AEFB8();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Tear down the actor scene and publish the next story scene request. */
void cutscene_actor_scene_slot_exit(int slot)
{
    func_00019e10();
    func_0029DA44(0);
    story_event_resume_and_request_scene();
}

/* === Panel and chapter card slots === */
/*
 * Set up the panel scene. cutscene_panel_scene_init loads a base script,
 * restores panel context if present and runs the first VM pass.
 */
void cutscene_panel_scene_slot_init(s32 slot)
{
    /* Snapshot both flag bytes before installing the callbacks. Keep this
     * store order for KMC's scheduling of the two independent flag writes.
     */
    u8 flags32 = D_800E7A32;
    u8 flags33 = D_800E7A33;

    D_800E7A44.update = cutscene_panel_scene_slot_update;
    D_800E7A44.draw = cutscene_panel_scene_slot_draw;
    D_800E7A44.exit = cutscene_panel_scene_slot_exit;
    D_800E7A44.size = 0x5C;
    D_800E7A54 = 0;
    D_800E7A32 = flags32 | 9;
    D_800E7A33 = flags33 | 1;
    bzero(D_800E91D0, 0x5C);
    /* The script label 0x70 can lower 3 to 2, the value tested by the key 4 panel. */
    D_8022A99A = 3;
    cutscene_panel_scene_init();
}

/*
 * Tick before interpreting. A panel status query (0x6A) sees the status
 * from before this call to cutscene_panel_update_active. The VM return
 * value is discarded, so a return of -1 alone does not set the exit bit.
 */
void cutscene_panel_scene_slot_update(s32 slot)
{
    cutscene_script_timer_tick();
    func_00284288();

    if ((u8)D_8022A998 == 1) {
        u8 *flags = &D_800E7A32;
        u8 previous = *flags;

        D_8022A998 = 0;
        *flags = previous | 2;
    }

    /* Continue panel and bounds processing even if this tick requested exit. */
    cutscene_panel_update_active();
    cutscene_panel_scene_update_cursor();
    cutscene_panel_bounds_update();
}

/* Select a viewport and clip, draw panels, then reapply the clip for the bounds pass. */
void cutscene_panel_scene_slot_draw(s32 slot)
{
    /* Use the ordinary cursor for the single viewport advance and the
     * clip reads. The clip writes retain the volatile cursor advances.
     */
    if (func_00042c30() == 0) {
        CombatDrawCommand *viewport = g_display_list_cursor;
        g_display_list_cursor = viewport + 1;
        viewport->first = 0xDC080008;
        viewport->second = (u32)data_002867A0;
    } else {
        CombatDrawCommand *viewport = g_display_list_cursor;
        g_display_list_cursor = viewport + 1;
        viewport->first = 0xDC080008;
        viewport->second = (u32)(data_002867A0 + 0x10);
    }

    if (func_00042c30() == 0) {
        CombatDrawCommand *command = g_display_list_cursor;

        SCENE_CLIP_END(command, 0x004FC3BC);
    } else {
        CombatDrawCommand *command = g_display_list_cursor;

        SCENE_CLIP_END(command, 0x00A00780);
    }

    SCENE_PIPE_SYNC();
    cutscene_panel_scene_draw();
    /* This draw path also requests exit on status 0xD7, independently of D_8022A998. */
    if ((u8)(cutscene_get_dispatch_state_byte() ^ 0xD7) == 0) {
        u8 *flags = &D_800E7A32;

        *flags |= 2;
    }
    SCENE_PIPE_SYNC();

    if (func_00042c30() == 0) {
        CombatDrawCommand *command = g_display_list_cursor;

        SCENE_CLIP_END(command, 0x004FC3BC);
    } else {
        CombatDrawCommand *command = g_display_list_cursor;

        SCENE_CLIP_END(command, 0x00A00780);
    }

    SCENE_PIPE_SYNC();
    func_00290D50();
}

/*
 * Clean up the panels and select request 2 if a saved panel context
 * exists, or 0xFFFE otherwise. The saved script stream is a separate test.
 */
void cutscene_panel_scene_slot_exit(s32 slot)
{
    func_00019e10();
    cutscene_panel_scene_cleanup();

    if (D_8018F1A4 != 0) {
        D_800C4C26 = 2;
    } else {
        D_800C4C26 = 0xFFFE;
    }
}

/*
 * Install the card callbacks. In func_0028A310 the low 12 request bits
 * minus 0x431 select the variant. Values 0 through 4 select chapter sets
 * and 5 takes the mission entry path.
 */
void cutscene_chapter_card_slot_init(s32 slot)
{
    /* Snapshot both flag bytes before installing the callbacks. Keep this
     * store order for KMC's scheduling of the two independent flag writes.
     */
    u8 flags32 = D_800E7A32;
    u8 flags33 = D_800E7A33;

    D_800E7A44.update = cutscene_chapter_card_slot_update;
    D_800E7A44.draw = cutscene_chapter_card_slot_draw;
    D_800E7A44.exit = cutscene_chapter_card_slot_exit;
    D_800E7A44.size = 0x5C;
    D_800E7A54 = 0;
    D_800E7A32 = flags32 | 9;
    D_800E7A33 = flags33 | 1;
    bzero(D_800E91D0, 0x5C);
    /* The first VM pass precedes card allocation. Defer card operations until setup completes. */
    cutscene_chapter_card_scene_init();
}

/* Advance the timer, VM and card in that order, then consume a pending exit. */
void cutscene_chapter_card_slot_update(s32 slot)
{
    cutscene_script_timer_tick();
    func_00284288();
    cutscene_chapter_card_scene_update();

    if ((u8)D_8022A998 == 1) {
        u8 *flags = &D_800E7A32;
        u8 previous = *flags;

        D_8022A998 = 0;
        *flags = previous | 2;
    }
}

/* Set the card viewport and scissor before emitting the card display list. */
void cutscene_chapter_card_slot_draw(s32 slot)
{
    CombatDrawCommand *command = gTitleCardDisplayListCursor;

    /* Keep the volatile cursor advances for all four commands. */
    gTitleCardDisplayListCursor = command + 1;
    command[0].first = 0xDC080008;
    command[0].second = (u32)data_002867A0;
    gTitleCardDisplayListCursor = command + 2;
    command[1].first = 0xE7000000;
    command[1].second = 0;
    gTitleCardDisplayListCursor = command + 3;
    command[2].first = 0xED000000;
    command[2].second = 0x004FC3BC;
    gTitleCardDisplayListCursor = command + 4;
    command[3].first = 0xE7000000;
    command[3].second = 0;

    cutscene_chapter_card_scene_draw();
}

/* Release the card resources and request the next scene from the story. */
void cutscene_chapter_card_slot_exit(s32 slot)
{
    func_00019e10();
    func_0028a6e4();
    story_event_resume_and_request_scene();
}

/* === Battle scene and variant slots === */
/* Install the battle callbacks for scenes -3 and -10 and initialize the scene. */
void cutscene_battle_scene_slot_init(int slot)
{
    D_800E7A44.update = cutscene_battle_scene_slot_update;
    D_800E7A44.draw = cutscene_battle_scene_slot_draw;
    D_800E7A44.exit = cutscene_battle_scene_slot_exit;
    D_800E7A44.size = 0x5C;
    D_800E7A54 = 0;
    D_800E7A32 |= 9;
    D_800E7A33 |= 1;
    memset_00023780(D_800E91D0, 0x5C);
    func_0025FE4C();
    func_0029C9DC();
}

/*
 * Consume an earlier exit request before running the script. A new request
 * from that pass stays in D_8022A998, but status 0xD7 sets the slot exit
 * bit immediately. Both paths still reach the panel update.
 */
void cutscene_battle_scene_slot_update(int slot)
{
    if (D_8022A998 == 1) {
        u8 *flags = &D_800E7A32;
        D_8022A998 = 0;
        *flags |= 2;
    }
    func_002A0680();
    if ((u8)(cutscene_get_dispatch_state_byte() ^ 0xD7) == 0) {
        u8 *flags = &D_800E7A32;
        *flags |= 2;
    }
    func_002A6E50();
}

/* Clip when D_8023E050 returns zero and issue the draw call only with no pending request. */
void cutscene_battle_scene_slot_draw(int slot) {
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_8022A7D0);
    if (!D_8023E050()) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000060, 0x004FC35C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    if (D_8022A998 == 0) {
        D_8023C9EC();
    }
}

/*
 * Status 0xD7 releases descriptor 12 and takes the battle handoff.
 * Other statuses pass the slot to the variant exit path.
 */
void cutscene_battle_scene_slot_exit(int slot)
{
    func_00019e10();
    if ((u8)(cutscene_get_dispatch_state_byte() ^ 0xD7) == 0) {
        cutscene_release_descriptor_12_if_active();
        D_801CFC70 = 0;
        cutscene_resume_battle_if_state_d7();
    } else {
        cutscene_battle_variant_slot_exit(slot);
    }
}

/*
 * Use the shared battle draw callback with the variant entry points.
 * Publish status 1 before calling the next overlay.
 */
void cutscene_battle_variant_slot_init(int slot) {
    D_800E7A44.update = D_80226190;
    D_800E7A44.draw = cutscene_battle_scene_slot_draw;
    D_800E7A44.exit = D_802263C4;
    D_800E7A44.size = 0x5C;
    D_800E7A54 = 0;
    D_800E7A32 |= 9;
    D_800E7A33 |= 1;
    bzero(D_800E91D0, 0x5C);
    D_8022A980 = 1;
    /* The next overlay entry shares the preceding BSS end address. */
    ((void (*)(void))overlay_29a4c0_bss_end)();
}

/*
 * Variant 2 releases descriptor 12 and tries the status gated battle
 * handoff. Other variants reinstall battle callbacks, release scene
 * resources, clear the variant and resume story dispatch.
 */
void cutscene_battle_variant_slot_exit(int slot)
{
    func_00019e10();
    if (D_8022A981 == 2) {
        cutscene_release_descriptor_12_if_active();
        D_801CFC70 = 0;
        /* The handoff itself still requires 0xD7. Variant 2 alone cannot force it. */
        cutscene_resume_battle_if_state_d7();
    } else {
        battle_install_default_callbacks();
        cutscene_camera_free_transform();
        func_0029DA44(0);
        cutscene_release_battle_context();
        D_8022A981 = 0;
        story_event_resume_and_request_scene();
    }
}

/* === Fade slot === */
/*
 * Save the low half of id as a full word followed by the 0x58 byte view
 * block. These two fields account for the entire 0x5C byte workspace.
 */
void cutscene_fade_slot_init(int id) {
    D_800E7A44.update = cutscene_fade_slot_update;
    D_800E7A44.draw = cutscene_fade_slot_draw;
    D_800E7A44.exit = D_802267DC;
    D_800E7A44.size = 0x5C;
    D_800E7A54 = 0;
    D_800E7A32 |= 9;
    /* The fade sets mask 5 here where the other scenes set 1. */
    D_800E7A33 |= 5;
    bzero(D_800E91D0, 0x5C);
    *(s32 *)D_800E91D0 = (u16)id;
    *(Blk58 *)(D_800E91D0 + 4) = D_8022A720;
}

/*
 * State 1 requests exit without a color step. State 2 resumes normal
 * updates immediately. Reaching zero ticks leaves the last alpha in place
 * until a new fade or a stop request changes the state.
 */
void cutscene_fade_slot_update(int slot) {
    SceneFade *fade = (SceneFade *)g_cutscene_fade_state;
    if (fade == 0) {
        return;
    }
    if (fade->state == 1) {
        u8 *flags = &D_800E7A32;
        *flags |= 2;
        return;
    }
    if (fade->state == 2) {
        fade->state = 0;
    }
    if (fade->remaining > 0) {
        /*
         * Decrement first, then truncate the signed fraction toward zero.
         * A four tick fade from 0 to 255 produces 64, 128, 192, 255.
         */
        s16 remaining = fade->remaining - 1;
        fade->alpha = fade->target + (fade->start - fade->target) * remaining / fade->duration;
        fade->remaining = remaining;
    }
}

/* Pack red, green, blue and current alpha from high byte to low for the fade rectangle. */
void cutscene_fade_slot_draw(int slot) {
    SceneFade *fade = (SceneFade *)g_cutscene_fade_state;
    if (fade != 0) {
        func_00008A74(D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD9C0F9FA, 0);
        COMBAT_DRAW_PAIR(0xFA000000, (fade->red << 24) | (fade->green << 16) | (fade->blue << 8) | fade->alpha);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x5041C8);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* Clear remaining time on exit. Only an explicit stop (state 1) frees the shared block. */
void cutscene_fade_slot_exit(int slot)
{
    SceneFade *fade = (SceneFade *)g_cutscene_fade_state;

    if (fade != 0) {
        fade->remaining = 0;
        if (fade->state == 1) {
            resource_free(fade);
            g_cutscene_fade_state = 0;
        }
    }
}

/* === Scene selection and registration === */
/* Load the selected ROM range after cache invalidation and clear its BSS if present. */
#define LOAD_OVERLAY(name) { \
    os_inval_icache(name##_icache_text_start, name##_icache_data_start - name##_icache_text_start); \
    os_inval_dcache(name##_dcache_data_start, name##_dcache_bss_start - name##_dcache_data_start); \
    func_0002de50((u32)name##_dma_rom_start, name##_dma_text_start, \
        (u32)name##_dma_rom_end - (u32)name##_dma_rom_start); \
    if ((u8 *)name##_bss_start != name##_bss_end) \
        memset_00023780(name##_bss_start, name##_bss_end - name##_bss_start); \
}

/*
 * Use resource_id unless it is -1, which retains the previous signed
 * halfword. Requests below -2 allow a nonzero script trailer result to
 * override requested_scene. The fade request -2 preserves the scene byte.
 * Registration uses bounds (0, 0) to (319, 239) and a final argument of
 * 0x12C for ordinary scenes or 0xFFFF for the fade.
 */
void cutscene_dispatch_scene_request(s32 requested_scene, s32 resource_id) {
    s32 scene_id = requested_scene;
    s32 resolved_scene_id = 0;
    u8 *flags_ptr;
    u32 flags_val;

    if (resource_id != -1) {
        *(s16 *)0x8022A994 = resource_id;
    }
    if (scene_id < -2) {
        resolved_scene_id = func_00283E14(*(s16 *)0x8022A994);
    }
    if (resolved_scene_id != 0) {
        scene_id = resolved_scene_id;
    }
    /* Store the low byte before checking whether a callback will be installed. */
    if (scene_id != -2) {
        *(s8 *)0x8022AC80 = scene_id;
    }
    /* Only -10 through -2 pass. The switch has no arm for -5, even for trailer 3. */
    if ((u32)(scene_id + 10) >= 9U) {
        return;
    }
    switch (scene_id) {
    /* Trailer 7 selects battle variant 2. Trailer 2 below selects variant 1. */
    case -9:
        LOAD_OVERLAY(overlay_29a4c0);
        LOAD_OVERLAY(overlay_2a8d20);
        cutscene_set_scene_mode(2);
        *(s8 *)0x8022A981 = 2;
        func_80076F5C(0xC000, resource_80226324, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    /* Trailer 6 shares one overlay between resource zero (panels) and other IDs (cards). */
    case -8:
        LOAD_OVERLAY(overlay_286bd0);
        cutscene_set_scene_mode(2);
        *(s8 *)0x8022A980 = 0;
        if (*(s16 *)0x8022A994 == 0) {
            func_80076F5C(0xC000, resource_80225C08, 0, 0, 0x13F, 0xEF, 0x12C);
        } else {
            func_80076F5C(0xC000, resource_80225F40, 0, 0, 0x13F, 0xEF, 0x12C);
        }
        break;
    /* Trailer 5 clears the word at 0x8022A970 and explicitly selects mode zero. */
    case -7:
        *(s8 *)0x8022A980 = 0;
        LOAD_OVERLAY(overlay_29a4c0);
        LOAD_OVERLAY(overlay_2ae3c0);
        *(s32 *)0x8022A970 = 0;
        cutscene_set_scene_mode(0);
        func_80076F5C(0xC000, resource_80225A1C, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    case -6:
        LOAD_OVERLAY(overlay_29a4c0);
        LOAD_OVERLAY(overlay_2a8d20);
        cutscene_set_scene_mode(2);
        *(s8 *)0x8022A981 = 1;
        func_80076F5C(0xC000, resource_80226324, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    /* Trailer 4 shares the actor initializer with -7 but calls func_8024026C first. */
    case -4:
        *(s8 *)0x8022A980 = 0;
        LOAD_OVERLAY(overlay_29a4c0);
        LOAD_OVERLAY(overlay_2ae3c0);
        func_8024026C();
        func_80076F5C(0xC000, resource_80225A1C, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    /* Trailers 8 and 1 share the same battle scene registration. */
    case -10:
    case -3:
        *(s8 *)0x8022A980 = 0;
        LOAD_OVERLAY(overlay_29a4c0);
        LOAD_OVERLAY(overlay_2a8d20);
        cutscene_set_scene_mode(2);
        func_80076F5C(0xC000, resource_802260F0, 0, 0, 0x13F, 0xEF, 0x12C);
        break;
    /* Add a fade slot without loading a new overlay or changing the scene mode. */
    case -2:
        flags_ptr = &D_800E7A33;
        flags_val = *flags_ptr;
        *flags_ptr = flags_val | 8;
        func_80076F5C(0xC000, resource_8022643C, 0, 0, 0x13F, 0xEF, 0xFFFF);
        break;
    }
}

/*
 * Launch the script named by the low 12 bits of D_8018F1A0. The initial
 * scene -5 relies on trailer resolution for registration. Return the full
 * request read again after dispatch, plus one.
 */
int func_00282F58(void)
{
    u16 *request;

    /* Reset all eight sound request words and mark descriptor 12 uninitialized. */
    func_00208D80();
    func_00050614();
    D_801CFC70 = -1;
    /* Keep bit 0x4000 separately. A value of 1 bypasses the roster exclusion check. */
    if (D_8018F1A0 & 0x4000) {
        D_8022A7F0 = 1;
    } else {
        D_8022A7F0 = 0;
    }
    request = &D_8018F1A0;
    cutscene_dispatch_scene_request(-5, *request & 0xFFF);
    return *request + 1;
}
