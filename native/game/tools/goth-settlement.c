#include "game/battle_clash.h"
#include "game/map_unit.h"
#include "game/stage_site.h"
#include "game/stage_map_events.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_site.h"
#include "game/ovl03_terrain_height.h"
#include "game/sound_channel_table.h"
#include "game/unit_cleanup.h"

typedef struct {
    s32 state;
    u32 reserved;
    s32 next;
    u8 before_camera[0x1c - 12];
    void *camera;
    s32 action;
    u32 selected;
    u8 before_victory[0x1fe - 0x28];
    u8 remaining;
    u8 before_modes[0x256 - 0x1ff];
    u8 victory_mode, defeat_mode, unused;
    s8 units[8];
    u8 padding;
    u16 timers[8];
    u8 cells[8];
} StageOutcome;

typedef struct { float left, top, right, bottom; } StageBounds;
typedef struct { u8 reserved[10]; u16 payment; } MissionPayment;
typedef struct { u16 item, unused; s32 goth; u8 soldiers, reserved[3], active; } Rewards;
typedef struct { u32 reserved; u8 active; } CameraOwner;

extern StageOutcome g_outcome;
extern StageBounds g_bounds;
extern Rewards g_results;
extern MissionPayment g_payments[];
extern CameraOwner *g_camera_owner;
extern u8 g_stage_id, g_stage_flags, g_map_id, g_tick_rate, g_chaos_frame;
extern u16 g_camera_flags, g_site_flags;
extern u8 *g_cells, *g_site_members, g_site_member_count;
extern float g_event_pan, g_event_height;
extern void *g_event_camera, *g_active_event;
extern u32 g_player_goth;
extern SoundChannel g_result_audio;
extern s32 g_result_audio_state;
extern const u16 lc_goth_settings[2];
extern u16 lc_goth_drops[2];
extern u8 lc_reserve_buffer[];

void func_0002de50(u32 rom, void *destination, u32 size);
void func_0005c090(s32 id, s32 value);
s32 func_0005c110(s32 id);
void func_00121DA8(MapUnit *);
void func_00127154(s32, s32, s32);
s32 stage_site_sum_liberated_base(void);
s32 stage_site_find_boss_location(void);
s32 stage_site_is_hq_liberated(void);
s32 stage_is_protagonist_alive(void);
s32 func_00139D74(void);
void func_0003fc58(SoundChannel *);
void stage_map_restart_site_overview(int mode);
void bzero(void *destination, s32 size);
void os_inval_dcache(void *, s32);
void os_inval_icache(void *, s32);
s32 lc_settlement_award(u16 item, s32 mode);
s32 lc_reserve_entry(u16 item, s32 mode);

#define LOAD_OVERLAY(name) do { \
    extern u8 name##_icache_text_start[], name##_icache_data_start[]; \
    extern u8 name##_dcache_data_start[], name##_dcache_bss_start[]; \
    extern u8 name##_dma_rom_start[], name##_dma_rom_end[], name##_dma_text_start[]; \
    extern u8 name##_bss_start[], name##_bss_end[]; \
    os_inval_icache(name##_icache_text_start, name##_icache_data_start - name##_icache_text_start); \
    os_inval_dcache(name##_dcache_data_start, name##_dcache_bss_start - name##_dcache_data_start); \
    func_0002de50((u32)name##_dma_rom_start, name##_dma_text_start, \
                  name##_dma_rom_end - name##_dma_rom_start); \
    if (name##_bss_end != name##_bss_start) \
        bzero(name##_bss_start, name##_bss_end - name##_bss_start); \
} while (0)

static int scripted_event(void);
static int timed_event(void);
static int defeat(void);
static void settle(void);

s32 func_001390F0(void)
{
    int won = 0, site;
    if (!(g_active_event && g_outcome.state) && !(g_stage_flags & 2)) {
        if (scripted_event())
            return 1;
        if (!g_active_event && !g_outcome.state && !g_outcome.camera && timed_event())
            return 1;
    }
    if (defeat())
        return 1;
    if (g_outcome.victory_mode == 1)
        won = stage_is_boss_defeated();
    else if (g_outcome.victory_mode == 2)
        won = !g_outcome.remaining;
    if (func_0005c110(17) || !won || g_stage_id == 63)
        return 0;
    func_0005c090(33, 1);
    site = stage_site_find_boss_location();
    if (site != -1)
        g_stage_site_records[site].flags = (g_stage_site_records[site].flags & ~4) | 2;
    LOAD_OVERLAY(overlay_c);
    settle();
    g_outcome.state = 27;
    g_outcome.next = -1;
    g_stage_flags |= 1;
    if (g_result_audio_state != 11)
        func_0003FC40(&g_result_audio, 10, 10);
    if (g_stage_id == 54)
        func_0003fc58(&g_result_audio);
    return 1;
}

static int scripted_event(void)
{
    float x, z, horizontal, vertical;
    if (g_stage_id == 2) {
        int index;
        MapUnit *leader;
        if (!func_0005c110(0))
            return 0;
        leader = g_map_unit_ptrs[30];
        if ((leader->flags & 0x11) != MAP_UNIT_FLAG_WAKEABLE)
            return 0;
        leader->eset_node_id = 1;
        func_00121DA8(leader);
        LOAD_OVERLAY(overlay_a);
        stage_map_restart_site_overview(0);
        if (g_site_flags & 2) {
            for (index = 0; index < g_site_member_count; ++index) {
                u8 member = g_site_members[index];
                func_001072B8(g_map_unit_ptrs[member]);
                func_00127154(30, member, 0);
            }
        }
        return 1;
    }
    if (g_stage_id == 13 && !func_0005c110(17) && !func_0005c110(14) && (g_camera_flags & 8)) {
        horizontal = 217;
        vertical = 153;
    } else if (g_stage_id == 17 && !func_0005c110(17) && !func_0005c110(15) &&
               (g_stage_site_records[0].flags & 2) && !g_outcome.camera) {
        horizontal = 145;
        vertical = 32;
    } else {
        return 0;
    }
    x = g_bounds.left + (g_bounds.right - g_bounds.left) * horizontal / 256;
    z = g_bounds.top + (g_bounds.bottom - g_bounds.top) * vertical / 256;
    stage_map_begin_camera_action(x, func_000F315C(g_map_id, x, z), z, g_event_camera, 42);
    g_stage_flags |= 1;
    return 1;
}

static int timed_event(void)
{
    int slot;
    for (slot = 0; slot < 8; ++slot) {
        int id = g_outcome.units[slot];
        int matched;
        float position[3];
        if (id == -1)
            continue;
        matched = g_outcome.cells[slot] == g_cells[g_map_unit_ptrs[id]->map_cell];
        if (matched) {
            int step = (g_tick_rate + 1) * 2;
            if (g_outcome.timers[slot] > step) {
                g_outcome.timers[slot] -= step;
                continue;
            }
        }
        g_outcome.units[slot] = -1;
        g_outcome.timers[slot] = 0xffff;
        g_outcome.cells[slot] = 0;
        if (!matched)
            continue;
        g_event_height = g_event_pan = 0;
        func_00139DC0(slot, position);
        stage_map_begin_camera_action(position[0], position[1], position[2], g_event_camera, 44);
        g_outcome.selected = slot;
        g_camera_owner->active = 0;
        if (g_stage_id == 39) {
            g_outcome.action = slot + 1;
        } else if (g_stage_id == 51) {
            g_outcome.action = slot + 11;
            g_event_pan = slot == 0 ? -0.5f : slot == 1 ? 0.5f : 0;
        } else if ((g_stage_id == 47 || g_stage_id == 48 || g_stage_id == 60 || g_stage_id == 61) && slot < 7) {
            /* Retain the original read-only allocation owned by settlement. */
            static const u8 actions[124] = {4, 5, 7, 6, 8, 10, 9};
            g_outcome.action = actions[slot];
            if (slot == 1 || slot == 4)
                g_event_pan = -0.8f;
            else if (slot == 2 || slot == 5)
                g_event_pan = 0.8f;
        }
        return 1;
    }
    return 0;
}

static int defeat(void)
{
    int boss_lost, hq_lost;
    float position[3];
    if (g_outcome.defeat_mode != 1 && g_outcome.defeat_mode != 2)
        return 0;
    boss_lost = g_outcome.defeat_mode == 2 && !func_00139D74();
    hq_lost = !stage_site_is_hq_liberated();
    if (!stage_is_protagonist_alive()) {
        LOAD_OVERLAY(overlay_b);
        g_outcome.state = 28;
        g_outcome.next = -1;
        g_stage_flags |= 1;
    } else if (hq_lost || boss_lost) {
        func_0012EA80(hq_lost ? -1 : stage_site_find_boss_location(), position);
        stage_map_begin_camera_action(position[0], position[1], position[2], g_event_camera, 41);
    } else {
        return 0;
    }
    func_0005c090(33, 1);
    g_stage_flags &= ~2;
    return 1;
}

static inline int income(int base, int liberated, int chaos, const u16 *divisors)
{
    int gap = chaos - 50;
    return base + (gap < 0 ? -gap : gap) * liberated / divisors[gap >= 0];
}

static void settle(void)
{
    BattleSoldierPool *pool = &g_player_soldier_pool;
    int liberated, soldiers;
    g_results.active = 1;
    g_results.item = lc_goth_drops[0] ? lc_goth_drops[0] : lc_goth_drops[1];
    g_results.soldiers = stage_site_calc_bonus_soldiers();
    liberated = stage_site_sum_liberated_base();
    g_results.goth = income(g_payments[g_stage_id].payment, liberated, g_chaos_frame, lc_goth_settings);
    if (g_stage_id != 54) {
        g_player_goth += g_results.goth;
        if (g_player_goth > 9999999)
            g_player_goth = 9999999;
        lc_settlement_award(g_results.item, 0);
    }
    lc_goth_drops[0] = 0;
    if (g_stage_id != 54) {
        soldiers = 200 - pool->total_count;
        if (soldiers > g_results.soldiers)
            soldiers = g_results.soldiers;
        pool->total_count += soldiers;
        pool->reserve_count += soldiers;
    }
}

s32 lc_reserve_loader(u16 item, s32 mode)
{
    os_inval_icache(lc_reserve_buffer, 4096);
    os_inval_dcache(lc_reserve_buffer, 4096);
    func_0002de50(0x27c6000, lc_reserve_buffer, 4096);
    return lc_reserve_entry(item, mode);
}
