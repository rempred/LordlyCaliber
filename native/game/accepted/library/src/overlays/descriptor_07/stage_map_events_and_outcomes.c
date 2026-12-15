/*
 * Stage map events, mission outcomes and rewards.
 *
 * The scenario loader reads victory and defeat modes from section 0
 * bytes 1 and 2, then the starting clock and deadline from bytes 3 to 6.
 * Here MapUnit flags, StageSiteRecord flags and the stage clock decide
 * which event, camera action or outcome runs first.
 *
 * For a new timed tile, keep func_00139E70's slot choice, func_00139DC0's
 * point table and the stage flag written below in sync. For rewards,
 * distinguish the amounts sent to the results overlay from the capped
 * changes to g_player_goth and g_player_soldier_pool.
 */
#include "common/bcopy.h"
#include "game/stage_map_camera_pointer.h"
#include "common/types.h"
#include "game/battle_clash.h"
#include "game/scenario_loader_171ea0.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/ovl03_terrain_height.h"
#include "game/scenario_1b_rewards.h"
#include "game/sound_channel_table.h"
#include "game/sound_channel.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_events.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"
#include "game/unit_cleanup.h"
#include "game/stage_map_encounter_choices.h"

typedef struct RuntimeUnit RuntimeUnit;

extern u8 overlay_a_bss_start[];
extern u8 overlay_a_bss_end[];
extern u8 overlay_a_icache_text_start[];
extern u8 overlay_a_icache_data_start[];
extern u8 overlay_a_dcache_data_start[];
extern u8 overlay_a_dcache_bss_start[];
extern u8 overlay_a_dma_rom_start[];
extern u8 overlay_a_dma_rom_end[];
extern u8 overlay_a_dma_text_start[];
extern u8 overlay_b_bss_start[];
extern u8 overlay_b_bss_end[];
extern u8 overlay_b_icache_text_start[];
extern u8 overlay_b_icache_data_start[];
extern u8 overlay_b_dcache_data_start[];
extern u8 overlay_b_dcache_bss_start[];
extern u8 overlay_b_dma_rom_start[];
extern u8 overlay_b_dma_rom_end[];
extern u8 overlay_b_dma_text_start[];
extern u8 overlay_c_bss_start[];
extern u8 overlay_c_bss_end[];
extern u8 overlay_c_icache_text_start[];
extern u8 overlay_c_icache_data_start[];
extern u8 overlay_c_dcache_data_start[];
extern u8 overlay_c_dcache_bss_start[];
extern u8 overlay_c_dma_rom_start[];
extern u8 overlay_c_dma_rom_end[];
extern u8 overlay_c_dma_text_start[];
extern u8 D_800E7AB9;
extern u8 D_800E9C13;
extern u8 D_800EB0DC[];
extern u8 g_chaos_frame;
extern u16 D_801936B8[20];
extern u8 D_801952C1;
extern u8 *D_801952C4;
extern void *D_801AB850;
#include "game/stage_map_parameters.h"
extern f32 D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern s32 D_801F0DFC;
extern s32 D_801F0E00;
extern u16 D_801F0EBA;
extern u8 D_801F0FDE;
extern u8 D_801F1036, D_801F1037;
extern s32 D_801F3610;
extern u8 *D_801F361C;
extern u8 D_8018F481;
extern u32 g_player_goth;
extern f32 D_801F0D80;
extern u8 D_801F0DE0[];
extern s32 D_801F0DE8;
extern u8 D_801F365D;
extern f32 D_801F369C;
extern u32 *D_801F0D28;
extern u32 *D_801F0D2C;
extern u16 D_801952A4;
extern s32 D_801F1070;
extern u8 D_801975DA;
extern u16 g_stage_clock_hour;
extern u8 g_stage_clock_minute;
extern u8 D_801F0E0C;
extern u8 D_801F0E0D;

extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern void func_0005c090(s32, s32);
extern s32 func_0005c110(s32);
extern void func_00121DA8(RuntimeUnit *unit);
extern void func_00127154(s32, s32, s32);
extern s32 stage_site_sum_liberated_base(void);
extern s32 stage_site_find_boss_location(void);
extern void func_00130E60(u16, u8);
extern void func_0003fc58(SoundChannel *);
extern void os_inval_dcache(void *, s32);
extern void os_inval_icache(void *, s32);

static s32 stage_site_is_hq_liberated(void);
s32 stage_is_protagonist_alive(void);
static s32 func_00139D74(void);

/* Encounter weights, terrain classes and paired choices at a twenty byte stride. */
const u8 D_801ED740[32] = {
    0, 10, 0, 15, 30, 40, 30, 50, 0, 0, 0, 5, 35, 45, 55, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

const StageMapEncounterChoices D_801ED760 = {
    { 0, 1, 0, 2, 3, 4, 5, 6, 0, 0, 0, 7, 8, 9, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    {
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 69, 69, 56, 56, 0, 0, 78, 78, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 56, 56, 0, 0, 0, 0, 78, 78, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 39, 39, 0, 0, 75, 75, 0, 0, 0, 0, 71, 71, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 39, 39, 51, 51, 78, 78, 52, 52, 0, 0, 69, 69, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 56, 56, 75, 75, 0, 0, 0, 0, 71, 71, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 39, 39, 52, 52, 0, 0, 47, 48, 0, 0, 69, 69, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 56, 56, 71, 71, 0, 0, 60, 60, 78, 78, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 39, 39, 0, 0, 56, 57, 47, 48, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 75, 75, 59, 59, 0, 0, 56, 56, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 39, 39, 0, 0, 75, 61, 0, 0, 0, 0, 71, 71, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 39, 39, 51, 51, 0, 0, 52, 62, 0, 0, 69, 69, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 75, 75, 50, 50, 0, 0, 61, 61, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 51, 51, 57, 58, 47, 48, 0, 0, 60, 60, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 79, 79, 73, 73, 0, 0, 58, 58, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 41, 41, 51, 51, 0, 0, 52, 52, 0, 0, 71, 71, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 79, 79, 59, 59, 0, 0, 58, 58, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 57, 57, 53, 59, 0, 0, 73, 73, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 41, 41, 40, 40, 79, 79, 0, 0, 60, 60, 70, 70, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 41, 41, 40, 40, 62, 62, 47, 48, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 57, 57, 60, 60, 60, 60, 76, 76, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 51, 51, 0, 0, 52, 59, 0, 0, 58, 58, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 62, 62, 47, 47 },
        { 61, 61, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 57, 57, 59, 59 },
        { 61, 61, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 72, 72, 57, 57, 0, 0 },
        { 61, 61, 0, 0, 0, 0, 0, 0, 50, 53, 0, 0, 79, 58, 0, 0, 0, 0, 0, 0 },
        { 80, 80, 0, 0, 0, 0, 70, 70, 59, 59, 0, 0, 72, 72, 0, 0, 0, 0, 0, 0 },
        { 73, 73, 0, 0, 0, 0, 70, 70, 59, 59, 0, 0, 72, 72, 0, 0, 0, 0, 0, 0 },
        { 73, 73, 40, 40, 70, 70, 0, 0, 62, 62, 0, 0, 70, 70, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 57, 57, 0, 0, 60, 60, 76, 76, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 72, 72, 0, 0, 0, 0, 80, 73, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 53, 60, 0, 0, 58, 58, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 76, 76, 62, 62, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 61, 61, 0, 0, 0, 0, 0, 0, 50, 53, 0, 0, 0, 0, 0, 0, 57, 57, 49, 49 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 80, 80, 74, 74 },
        { 61, 61, 0, 0, 0, 0, 0, 0, 0, 0, 60, 60, 0, 0, 55, 55, 0, 0, 62, 62 },
        { 72, 72, 0, 0, 0, 0, 57, 57, 49, 53, 0, 0, 70, 74, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 41, 41, 0, 0, 68, 68, 0, 0, 58, 58, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 40, 40, 0, 0, 0, 0, 66, 66, 70, 70, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 73, 73, 65, 49, 0, 0, 74, 72, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 76, 80, 65, 68, 0, 0, 67, 64, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 50, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 50, 50, 0, 0, 0, 0, 0, 0, 56, 56, 0, 0, 0, 0, 0, 0 },
        { 0, 0, 0, 0, 50, 50, 52, 52, 0, 0, 0, 0, 67, 67, 0, 0, 0, 0, 0, 0 },
    },
    { 0, 0 },
};

const u16 D_801EDB18[36][4] = {
    { 0x0027, 0x8031, 0x809B, 0x80E8 },
    { 0x0028, 0x8032, 0x809C, 0x80E9 },
    { 0x0029, 0x8033, 0x809C, 0x80DE },
    { 0x002F, 0x8031, 0x80BE, 0x80BE },
    { 0x0030, 0x80BE, 0x80BE, 0x80BE },
    { 0x0031, 0x8069, 0x0006, 0x0017 },
    { 0x0032, 0x0016, 0x0001, 0x0002 },
    { 0x0033, 0x0015, 0x0001, 0x0002 },
    { 0x0034, 0x0008, 0x0001, 0x0002 },
    { 0x0035, 0x0001, 0x8001, 0x80A8 },
    { 0x0037, 0x8026, 0x803D, 0x809B },
    { 0x0038, 0x0002, 0x0002, 0x0002 },
    { 0x0039, 0x8006, 0x0002, 0x0002 },
    { 0x003A, 0x8008, 0x0002, 0x0002 },
    { 0x003B, 0x8037, 0x0002, 0x0002 },
    { 0x003C, 0x8063, 0x0002, 0x0002 },
    { 0x003D, 0x806F, 0x0002, 0x0002 },
    { 0x003E, 0x807C, 0x0002, 0x0002 },
    { 0x003F, 0x8100, 0x000D, 0x0003 },
    { 0x0040, 0x8101, 0x000B, 0x0003 },
    { 0x0041, 0x8102, 0x000C, 0x0003 },
    { 0x0042, 0x8103, 0x000E, 0x0003 },
    { 0x0043, 0x0013, 0x0011, 0x0005 },
    { 0x0044, 0x0013, 0x0012, 0x0005 },
    { 0x0045, 0x0004, 0x0004, 0x0004 },
    { 0x0046, 0x0009, 0x000A, 0x0005 },
    { 0x0047, 0x0004, 0x0004, 0x0004 },
    { 0x0048, 0x000F, 0x0010, 0x0005 },
    { 0x0049, 0x0011, 0x0006, 0x0006 },
    { 0x004A, 0x0007, 0x0005, 0x0005 },
    { 0x004B, 0x0002, 0x0004, 0x0004 },
    { 0x004C, 0x0013, 0x0014, 0x0005 },
    { 0x004E, 0x0001, 0x0004, 0x0004 },
    { 0x004F, 0x808E, 0x80A8, 0x80DE },
    { 0x0050, 0x8091, 0x80B2, 0x80DF },
    { 0x0000, 0x0000, 0x0000, 0x0000 },
};
static const u32 s_padding_801EDC38[2] = { 0 };

/* === Event priority === */
/*
 * Return 1 after handling a stage event, a timed slot, defeat or victory,
 * in that order. Return 0 to let the caller continue the map update.
 * An early event can therefore postpone both outcome checks.
 */
s32 func_001390F0(void) {
    f32 position[3];
    f32 event_position[3];
    f32 denominator;
    f32 y_delta;
    f32 negative_offset;
    f32 positive_offset;
    f32 x_delta;
    f32 x_base;
    f32 y_base;
    f32 zero_float;
    s32 site_index;
    s32 map_speed;
    s32 timer_step;
    u32 event_state;
    s32 eligibility;
    s32 signed_invalid;
    s8 *slot_unit_ptr;
    s32 slot_val;
    u16 *slot_timer_ptr;
    s32 slot_check;
    u16 stage_reward_id;
    u32 new_money;
    u32 slot_idx;
    u32 *money;
    BattleSoldierPool *reward_pair;
    u8 *slot_flag_ptr;
    s32 bonus_soldiers;
    s32 total_soldiers, soldier_limit;
    u8 dispatch_stage;
    u32 event_dispatch_index;
    s32 member_count;
    u8 stage_id;
    u8 defeat_mode;
    u8 victory_mode;
    MapUnit *unit;
    s8 *event_owner;
    u8 *state_base;
    u16 invalid_timer;

    /*
     * Skip both event paths if camera and map state are both busy,
     * or if mask 2 is set. The outcome checks still run.
     */
    if ((!D_801F3610 || !*(s32 *)D_801F0DE0) && !(D_801F365D & 2)) {
        stage_id = D_8018F481;
        /*
         * Stage 2 needs stage flag 0 and a wakeable but inactive unit 30.
         * Node 1 runs the common wake setup with no extra node action.
         */
        if (stage_id == 2) {
            if (func_0005c110(0) && (g_map_unit_ptrs[30]->flags & 0x11) == 0x10) {
                unit = g_map_unit_ptrs[30];
                unit->eset_node_id = 1;
                func_00121DA8((RuntimeUnit *)unit);
                os_inval_icache(overlay_a_icache_text_start, overlay_a_icache_data_start - overlay_a_icache_text_start);
                os_inval_dcache(overlay_a_dcache_data_start, overlay_a_dcache_bss_start - overlay_a_dcache_data_start);
                func_0002de50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
                    (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
                if (&overlay_a_bss_start[0] != &overlay_a_bss_end[0]) {
                    bzero(overlay_a_bss_start, overlay_a_bss_end - overlay_a_bss_start);
                }
                stage_map_restart_site_overview(0);
                /*
                 * The wake consumes this call even when site 7 lacks flag 0x02
                 * or has no occupants.
                 */
                if (!(g_stage_site_records[7].flags & 2)) {
                    return 1;
                }
                member_count = D_801952C1;
                if (member_count == 0) {
                    return 1;
                }
                /*
                 * Read the count and list pointer at site offsets +0x15 and
                 * +0x18 from the text base. The unsigned ID always passes the
                 * nonnegative test, so the count alone bounds the list.
                 */
                for (slot_idx = 0; (s32)slot_idx < (s32)D_801952C1; slot_idx++) {
                    u8 *member = D_801952C4 + slot_idx;
                    s32 member_id = *member;
                    if (member_id >= 0) {
                        func_001072B8(g_map_unit_ptrs[member_id]);
                        func_00127154(0x1E, member_id, 0);
                    }
                }
                return 1;
            }
        } else {
            do {
                /*
                 * Stage 0x0D checks mask 8 of the ESET condition word while
                 * stage flags 0x11 and 0x0E are clear.
                 */
                if (stage_id == 0xD && func_0005c110(0x11) == 0) {
                    if (func_0005c110(0xE) != 0) {
                        break;
                    }
                    if (!(D_801F0EBA & 8)) {
                        break;
                    }
                    /* Interpolate X and Z by 217/256 and 153/256 of the map spans. */
                    x_delta = D_801F0DA0;
                    x_base = D_801F0D98;
                    x_delta -= x_base;
                    x_delta *= 217.0f;
                    denominator = 256.0f;
                    x_delta /= denominator;

                    y_base = D_801F0D9C;
                    y_delta = (D_801F0DA4 - y_base) * 153.0f / denominator;
                    x_base += x_delta;
                    y_base += y_delta;
                } else {
                    /*
                     * Stage 0x11 needs flags 0x11 and 0x0F clear, site 0 mask 0x02
                     * set and a zero word at D_801F0DFC. Its grid point is (145, 32).
                     */
                    if (D_8018F481 != 0x11 || func_0005c110(0x11) != 0 ||
                        func_0005c110(0xF) != 0 || !(g_stage_site_records[0].flags & 2) ||
                        D_801F0DFC != 0) {
                        break;
                    }
                    x_delta = D_801F0DA0;
                    x_base = D_801F0D98;
                    x_delta -= x_base;
                    x_delta *= 145.0f;
                    denominator = 256.0f;
                    x_delta /= denominator;

                    y_base = D_801F0D9C;
                    y_delta = (D_801F0DA4 - y_base) * 32.0f / denominator;
                    x_base += x_delta;
                    y_base += y_delta;
                }
                /*
                 * The second horizontal coordinate is Z. Sample Y at that point.
                 * Camera action 0x2A sets stage flag 0x0E or 0x0F and enters state 0x1D.
                 */
                position[0] = x_base;
                position[2] = y_base;
                position[1] = func_000F315C(D_800E7AB9, x_base, y_base);
                stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 0x2A);
                D_801F365D = (u8)(D_801F365D | 1);
                return 1;
            } while (0);
        }

        /* === Timed tile events === */
        /* Unlike the first gate, any one of these three words stops the scan. */
        do {
            if (D_801F3610) {
                break;
            }
            state_base = D_801F0DE0;
            if (*(s32 *)state_base || D_801F0DFC) {
                break;
            }

            slot_idx = 0;
            signed_invalid = -1;
            invalid_timer = 0xFFFF;
            negative_offset = -0.8f;
            positive_offset = 0.8f;
            /*
             * Three arrays of eight entries start at offsets from D_801F0DE0.
             * They store tile bytes (+0x272), remaining halfwords (+0x262) and
             * signed unit indices (+0x259). An index of -1 marks an unused slot.
             */
            slot_flag_ptr = state_base + 0x272;
            event_state = (u32)(state_base + 0x262);
            slot_timer_ptr = (u16 *)event_state;
            slot_unit_ptr = (s8 *)(state_base + 0x259);
            do {
                slot_val = *slot_unit_ptr;
                if (slot_val != signed_invalid) {
                    /*
                     * Read the current unit through the pointer bank. Only the auxiliary
                     * tile byte must match, so another cell with that byte still counts.
                     */
                    unit = g_map_unit_ptrs[slot_val];
                    state_base = D_801F361C;
                    state_base += unit->map_cell;
                    slot_val = *state_base;
                    slot_check = *slot_flag_ptr;
                    if (slot_check == slot_val) {
                        slot_check = *slot_timer_ptr;
                        /*
                         * func_0013A3D8 starts at 300 or 600. Subtract twice the map_speed
                         * byte plus two, saturating at zero. Speed zero takes 150 or 300
                         * uninterrupted scans. The timed indicator does not scale this step.
                         */
                        map_speed = D_800E9C13;
                        timer_step = (map_speed + 1) * 2;
                        *slot_timer_ptr = (slot_check < timer_step)
                            ? 0
                            : slot_check - timer_step;
                        if (*slot_timer_ptr == 0) {
                            /*
                             * Release the first expired slot before camera action 0x2C.
                             * Later slots wait until the next eligible call.
                             */
                            zero_float = 0.0f;
                            D_801F369C = zero_float;
                            D_801F0D80 = zero_float;
                            *slot_unit_ptr = signed_invalid;
                            *slot_timer_ptr = invalid_timer;
                            *slot_flag_ptr = 0;
                            func_00139DC0(slot_idx, event_position);
                            stage_map_begin_camera_action(event_position[0], event_position[1], event_position[2], D_8018F58C, 0x2C);
                            /*
                             * Save the slot at D_801F0E04. State 0x1F uses it together with
                             * the stage flag index at D_801F0E00 and the pan offset below.
                             */
                            event_owner = D_801AB850;
                            *(u32 *)(event_state - 0x23E) = slot_idx;
                            event_owner[4] = 0;

                            /* Subtracting 0x27 makes stage 0x27 case 0 and stage 0x33 case 12. */
                            dispatch_stage = D_8018F481;
                            event_dispatch_index = dispatch_stage - 0x27;
                            switch (event_dispatch_index) {
                            case 0:
                                D_801F0E00 = slot_idx + 1;
                                D_801F0D80 = 0.0f;
                                break;
                            /*
                             * Stages 0x2F, 0x30, 0x3C and 0x3D use flags 4, 5, 7, 6, 8, 10, 9
                             * in slot order. Pan offsets repeat 0, -0.8, +0.8 for slots 0 to 5
                             * and return to zero for slot 6.
                             */
                            case 8:
                            case 9:
                            case 21:
                            case 22:
                                switch (slot_idx) {
                                case 0:
                                    D_801F0E00 = 4;
                                    D_801F0D80 = 0.0f;
                                    break;
                                case 1:
                                    D_801F0E00 = 5;
                                    D_801F0D80 = negative_offset;
                                    break;
                                case 2:
                                    D_801F0E00 = 7;
                                    D_801F0D80 = positive_offset;
                                    break;
                                case 3:
                                    D_801F0E00 = 6;
                                    D_801F0D80 = 0.0f;
                                    break;
                                case 4:
                                    D_801F0E00 = 8;
                                    D_801F0D80 = negative_offset;
                                    break;
                                case 5:
                                    D_801F0E00 = 0xA;
                                    D_801F0D80 = positive_offset;
                                    break;
                                case 6:
                                    D_801F0E00 = 9;
                                    D_801F0D80 = 0.0f;
                                    break;
                                default:
                                    break;
                                }
                                break;
                            /* Stage 0x33 uses flags starting at 11 and offsets -0.5, +0.5, 0. */
                            case 12: {
                                /* Define the shared result before either test to preserve the retail
                                 * return-value sets on the two half-unit paths. */
                                s32 result;
                                D_801F0E00 = slot_idx + 0xB;
                                result = 1;
                                if (slot_idx == 0) {
                                    D_801F0D80 = -0.5f;
                                } else if (slot_idx == result) {
                                    D_801F0D80 = 0.5f;
                                } else {
                                    D_801F0D80 = 0.0f;
                                }
                                break;
                            }
                            default:
                                break;
                            }
                            /* Keep this exit shared until late scheduling; a direct return gives the
                             * bounds checks an earlier equivalent return stub instead of the retail one. */
                            return 1;
                        }
                    } else {
                        /* A changed tile cancels this slot and continues the same scan. */
                        *slot_unit_ptr = signed_invalid;
                        *slot_timer_ptr = invalid_timer;
                        *slot_flag_ptr = 0;
                    }
                }
                slot_flag_ptr += 1;
                slot_timer_ptr += 1;
                slot_idx += 1;
                slot_unit_ptr += 1;
            } while ((s32)slot_idx < 8);
        } while (0);
    }

    /* === Defeat precedes victory === */
    /*
     * Modes 1 and 2 check HQ and characters. Only mode 2 checks time.
     * Later failures overwrite earlier reasons, so character loss (1)
     * outranks HQ loss (2), which outranks timeout (3).
     */
    defeat_mode = D_801F1037;
    event_state = 0;
    do {
        if (defeat_mode != 1) {
            if (defeat_mode != 2) {
                break;
            }
            /* A missed deadline turns the negated boolean into all ones, then 3. */
            event_state = (0 - (func_00139D74() == 0)) & 3;
        }
        if (stage_site_is_hq_liberated() == 0) {
            event_state = 2;
        }
        if (stage_is_protagonist_alive() == 0) {
            event_state = 1;
        }
    } while (0);
    if (event_state != 0) {
        /* Reason 1 loads the defeat overlay and enters state 0x1C directly. */
        if (event_state == 1) {
            os_inval_icache(overlay_b_icache_text_start, overlay_b_icache_data_start - overlay_b_icache_text_start);
            os_inval_dcache(overlay_b_dcache_data_start, overlay_b_dcache_bss_start - overlay_b_dcache_data_start);
            func_0002de50((u32)overlay_b_dma_rom_start, overlay_b_dma_text_start,
                (u32)overlay_b_dma_rom_end - (u32)overlay_b_dma_rom_start);
            if (&overlay_b_bss_start[0] != &overlay_b_bss_end[0]) {
                bzero(overlay_b_bss_start, overlay_b_bss_end - overlay_b_bss_start);
            }
            *(s32 *)D_801F0DE0 = 0x1C;
            D_801F0DE8 = -1;
            D_801F365D = (u8)(D_801F365D | 1);
        } else {
            /*
             * Camera action 0x29 leads to the same state. A site of -1
             * selects HQ, including when the timeout's boss lookup misses.
             */
            if (event_state == 2) {
                func_0012EA80(-1, position);
                stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 0x29);
            } else if (event_state == 3) {
                func_0012EA80(stage_site_find_boss_location(), position);
                stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 0x29);
            }
        }
        /* Both outcomes set stage flag 0x21. Defeat also clears mask 2 here. */
        func_0005c090(0x21, 1);
        D_801F365D = (u8)(D_801F365D & 0xFD);
        return 1;
    }

    /* === Victory conditions === */
    /*
     * Mode 1 uses the boss predicate. Mode 2 reads the cached count
     * of active nonplayer units with source index at least 30. Other
     * modes leave event_state at zero.
     */
    victory_mode = D_801F1036;
    switch (victory_mode) {
    case 1:
        event_state = stage_is_boss_defeated();
        break;
    case 2:
        if (D_801F0FDE == 0) {
            event_state = 1;
        }
        break;
    }
    /* Stage flag 0x11 or stage 0x3F suppresses even a successful test. */
    if (func_0005c110(0x11) != 0) {
        return 0;
    }
    eligibility = (D_8018F481 != 0x3F) & (event_state != 0);
    if (eligibility) {
        func_0005c090(0x21, 1);
        /*
         * The boss lookup can return a fixed site (6 on stage 8, 0 on the
         * timed stages) or search by position. A miss skips this write.
         */
        site_index = stage_site_find_boss_location();
        if (site_index != -1) {
            /*
             * Clear 0x04 and set 0x02 before summing rewards. Both capture
             * and liberation in stage_map_dispatch_pending_unit_requests
             * leave this same pair of bits. The victory write skips the
             * alignment score in func_0012FBB8 entirely.
             */
            g_stage_site_records[site_index].flags =
                (g_stage_site_records[site_index].flags & 0xFFFB) | 2;
        }
        /* === Results overlay and grants === */
        os_inval_icache(overlay_c_icache_text_start, overlay_c_icache_data_start - overlay_c_icache_text_start);
        os_inval_dcache(overlay_c_dcache_data_start, overlay_c_dcache_bss_start - overlay_c_dcache_data_start);
        func_0002de50((u32)overlay_c_dma_rom_start, overlay_c_dma_text_start,
            (u32)overlay_c_dma_rom_end - (u32)overlay_c_dma_rom_start);
        if (&overlay_c_bss_start[0] != &overlay_c_bss_end[0]) {
            bzero(overlay_c_bss_start, overlay_c_bss_end - overlay_c_bss_start);
        }
        /*
         * Prefer the first item in D_801936B8 if nonzero. The second item
         * is passed through even if zero. The byte at D_8021C74C starts results.
         */
        stage_reward_id = D_801936B8[0];
        D_8021C74C = 1;
        if (stage_reward_id != 0) {
            D_8021C740 = stage_reward_id;
        } else {
            D_8021C740 = D_801936B8[1];
        }
        {
            s32 amount;
            s32 threshold_value;
            s32 base_value;
            /*
             * Both helpers count sites with 0x02. For soldiers, rate 0xFF
             * means 50, otherwise take the low seven bits. Multiply base by
             * (rate / 100.0f), then by 0.01 and truncate per site. Replace
             * each zero with one. The sum narrows to a byte before the cap.
             */
            D_8021C748.count = stage_site_calc_bonus_soldiers();
            amount = stage_site_sum_liberated_base();
            /*
             * During play, func_0012FBB8 reduces Chaos Frame C at scores
             * of 31 or more. On site loss,
             * stage_site_penalize_chaos_frame subtracts 2 unless rate is 0xFF.
             * Both clamp to 0 through 100. Here C only scales the site sum.
             */
            threshold_value = g_chaos_frame;
            /* The base award is a halfword in a table with 12 bytes per stage. */
            base_value = D_801E7E10[D_8018F481].base_value;
            /*
             * Add abs(C - 50) times the sum to the stage award after dividing
             * the product by 25 below 50, or by 50 otherwise. At 0, 50 and 100
             * the extra Goth is twice the sum, zero and the sum respectively.
             */
            if (threshold_value < 50) {
                D_8021C744 = (((50 - threshold_value) > 0 ? (50 - threshold_value) : (threshold_value - 50)) * amount / 25) + base_value;
            } else {
                D_8021C744 = (((threshold_value - 50) > 0 ? (threshold_value - 50) : (50 - threshold_value)) * amount / 50) + base_value;
            }
        }
        /*
         * Stage 0x36 computes all targets but skips the Goth, item and
         * soldier grants. The primary item field still clears below.
         */
        if (D_8018F481 != 0x36) {
            money = &g_player_goth;
            new_money = *money + D_8021C744;
            *money = new_money;
            /* Limit the balance after addition to 9,999,999 Goth. */
            if (new_money > 0x98967FU) {
                *money = 0x98967F;
            }
            func_00130E60(D_8021C740, 0);
        }
        D_801936B8[0] = 0;
        /*
         * For totals up to 200, add the smaller of remaining room and
         * the bonus byte to both total and reserve. Leave the displayed
         * bonus intact even when only part of it fits.
         */
        soldier_limit = 200;
        if (D_8018F481 != 0x36) {
            reward_pair = &g_player_soldier_pool;
            total_soldiers = reward_pair->total_count;
            bonus_soldiers = D_8021C748.count;
            /* Keep the byte view in this comparison and the integer view below.
             * Earlier commoning otherwise reuses the comparison subtraction. */
            if ((soldier_limit - (u8)total_soldiers) < (s32)bonus_soldiers) {
                s32 reserve;
                reserve = g_player_soldier_pool.reserve_count;
                /* An existing total above 200 would reduce the reserve here. */
                reserve += soldier_limit - total_soldiers;
                reward_pair->total_count = 0xC8;
                g_player_soldier_pool.reserve_count = reserve;
            } else {
                reward_pair->total_count = total_soldiers + bonus_soldiers;
                g_player_soldier_pool.reserve_count += bonus_soldiers;
            }
        }
        {
            u8 flags;
            u8 *final_state;
            s32 final_word;
            flags = D_801F365D;
            final_state = D_800EB0DC;
            final_word = *(s32 *)final_state;
            /* State 0x1B runs the results sequence even on stage 0x36. */
            *(s32 *)D_801F0DE0 = 0x1B;
            D_801F0DE8 = -1;
            D_801F365D = (u8)(flags | 1);
            if (final_word != 0xB) {
                func_0003FC40((SoundChannel *)(final_state - 0x2C), 0xA, 0xA);
            }
            if (D_8018F481 != 0x36) {
                return 1;
            }
            func_0003fc58((SoundChannel *)(final_state - 0x2C));
        }
        return 1;
    }
    return 0;
}

/* === Mission predicates === */
/*
 * Return 1 when unit 30 has lost WAKEABLE (0x10). Clearing ACTIVE
 * alone is insufficient. Stages 0x2D and 0x2E require the same loss
 * on unit 31. Stage 8 can also succeed by holding site 6.
 */
s32 stage_is_boss_defeated(void)
{
    u32 stage = D_8018F481;
    u32 *unit;

    /* D_801F0D28 and D_801F0D2C are slots 30 and 31 of the pointer bank. */
    if (stage == 0x2D || stage == 0x2E) {
        /* KMC reuses the stage test register for the first unit flag. */
        stage = *D_801F0D28;
        stage &= 0x10;
        if (stage) {
            return 0;
        }
        unit = D_801F0D2C;
    } else {
        /* D_801952A4 is the flags halfword six site strides after site 0. */
        if ((u8)stage == 8 && (D_801952A4 & 2)) {
            return 1;
        }
        unit = D_801F0D28;
    }
    if (*unit & 0x10) {
        return 0;
    }
    return 1;
}

/*
 * Return 1 only if the first HQ (mask 0x10) has 0x02. Missing HQ
 * and a first HQ without 0x02 both fail, regardless of later sites.
 */
static s32 stage_site_is_hq_liberated(void) {
    s32 i;
    for (i = 0; i < D_801F1070; i++) {
        u16 f = g_stage_site_records[i].flags;
        if (f & 0x10) {
            if (!(f & 2)) {
                break;
            }
            return 1;
        }
    }
    return 0;
}

/*
 * Require player character 1 to have HP and no petrification (0x04).
 * On stage 4 the scenario character indexed by D_801975DA must also
 * pass. Return 1 only when all required checks succeed.
 */
s32 stage_is_protagonist_alive(void) {
    s32 r = 0;
    if (g_player_character_records[1].record.hp != 0) {
        u32 v = g_player_character_records[1].record.status_flags & 4;
        r = v == 0;
    }
    /* D_801975DA is the first member of squad 40 (stride 0x19). */
    if (r == 1 && D_8018F481 == 4) {
        r = 0;
        if (g_scenario_character_records[D_801975DA].hp != 0) {
            u32 v = g_scenario_character_records[D_801975DA].status_flags & 4;
            r = v == 0;
        }
    }
    return r;
}

/*
 * Return 1 strictly before the deadline. Equality times out. Only
 * hours and minutes participate, with no day rollover. The section 0
 * loader converts a deadline hour of zero to 0xFF.
 */
static s32 func_00139D74(void) {
    return g_stage_clock_hour * 60 + g_stage_clock_minute < D_801F0E0C * 60 + D_801F0E0D;
}
