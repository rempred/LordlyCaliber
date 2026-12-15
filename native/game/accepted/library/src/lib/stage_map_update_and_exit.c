/*
 * Dispatch stage map input, unit orders, events and battles.
 * Handle scene changes and release panels, textures and story programs
 * when the map closes.
 */
#include "common/bcopy.h"
#include "game/stage_map_camera_pointer.h"
#include "game/stage_map_resources.h"
#include "game/battle_clash.h"
#include "game/scenario_177ed0.h"
#include "game/scenario_loader_165fc0.h"
#include "game/scenario_loader_171ea0.h"
#include "game/scenario_loader_1a4c10.h"
#include "game/ovl09_draw.h"
#include "game/scenario_1a9290.h"
#include "game/stage_map_selection.h"
#include "game/stage_map_lighting.h"
#include "game/stage_map_draw.h"
#include "game/stage_map_display.h"
#include "game/stage_map_commands.h"
#include "game/stage_map_requests.h"
#include "game/stage_map_dialog_calls.h"
#include "game/boot_command_stream.h"

#include "game/sound_channel.h"

typedef signed long long s64;
typedef unsigned long long u64;
typedef double f64;
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void *resource_free(void *);
void os_inval_dcache(void*,s32);
void os_inval_icache(void*,s32);
f32 func_00020bf0(f32);
extern u32 func_00022e60(void);
f32 sinf(f32);
void func_0003fb94(SoundChannel *channel, s32 request);
void func_0003fcfc(void);
void func_0003fd74(SoundChannel *channel, s32 gain);
typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date420;
s32 calendar_increment_day(Date420 *date);
void story_event_free_programs(void);
s32 func_0004813C(s32);
void panel_destroy_all(void);
void func_0005c078(void);
void func_0005c090(s32,s32);
s32 func_0005c110(s32);
void func_000ecabc(s32);
void func_000EE050(void);
s32 func_000f7e5c(s32 source_slot, u8 red);
void func_00101CE0(void);
void func_00105A6C(void);
void func_0010756C(void);
void func_00108C1C(f32 *x, f32 *z, s32 mode);
void func_001094BC(void);
s32 stage_map_get_waypoint_camera_action(void);
typedef struct Func0010DDB4Transform Func0010DDB4Transform;
s32 func_0010DDB4(Func0010DDB4Transform *transform);
void stage_map_pan_camera_from_cursor(f32);
void stage_map_update_camera_zoom(void);
void stage_map_update_cursor_center_counter(void);
void func_00113C60(void);
void func_00114C40(void);
void func_00118644(s32 source_index, s32 location);
void stage_prepare_battle_clash(s32,s32);
typedef struct RuntimeUnit RuntimeUnit;
void map_unit_clear_opposing_pursuit_and_event_slot(RuntimeUnit *unit);
void stage_map_update_idle_input_and_units(void);
void stage_map_handle_unit_or_site_selection(void);
s32 stage_map_update_main_command_menu(void);
void stage_map_save_and_clear_runtime_state(void);
s32 stage_map_update_clash_dialog(void);
void stage_map_handle_deployment_selection(void);
void stage_map_set_legion_formation_and_reopen_menu(void);
void stage_map_handle_route_formation_selection(void);
void stage_map_focus_on_list_selection(void);
void stage_map_shift_units_on_tile_0x17(void);
void stage_map_finish_text_dialog(void);
void stage_map_update_unit_pushback(void);
void stage_map_update_hq_event_dialog(void);
void stage_site_load_records_or_refresh_occupants(s32);
void stage_rebuild_character_recovery_exclusions(void);
void stage_cleanup_post_stage_player_army(void);
void map_unit_detach_from_legion_on_undeploy(u32 *unit);
s32 func_0012E968(void *unit);
void stage_update_day_night_class_forms(s32);
s32 stage_is_id_3f_to_42(void);
void stage_deploy_initial_player_units(void);
void stage_map_clear_all_unit_paths(void);
void stage_tick_battle_attack_option_timers(void);
s32 func_00131660(void);
s32 func_00131984(void);
void stage_map_release_timed_indicator(void);
void stage_map_close_item_panels(void);
void stage_map_open_item_panel(s32 selector);
void func_00132CBC(void);
void stage_map_copy_framebuffer(void);
void stage_map_free_framebuffer_copy(void);
void stage_map_free_squad_display(void);
s32 func_001390F0(void);
s32 stage_is_protagonist_alive(void);
void func_0013B64C(void);
void func_0013B888(void);
void func_0013BC5C(void);
void func_0013BE34(void);
void func_0013C060(void);
void func_00147BDC(void *unit);
s32 func_00147DA0(s32 id);
void stage_map_free_shared_sprite_textures(void);
void stage_map_release_clash_panels(void);
void func_00177ED0(void);
void func_0017828C(void);
void scenario_end_update_sequence(void);
void func_001960A8(void);
s32 func_001A4058(void);
void func_001A4270(void);
void stage_site_return_to_map_after_panel(void);
void stage_site_return_to_unit_menu_after_panel(void);
void func_001911E8(void);
s32 stage_map_update_clash_transition(void);
void scenario_handle_legion_slot_input(void);
void func_00191DE8(void);
void func_0018BAB4(void);
void stage_map_animate_site_overview_strips(void);
void stage_map_wait_for_overview_panel_close(void);
void scenario_handle_squad_leader_input(void);
void func_0019BDD4(void);
void scenario_handle_site_item_exchange(void);
void stage_map_handle_site_legion_editor_input(void);
void scenario_handle_site_member_exchange(void);
void func_0016FA90(void);
s32 func_001BF2A8(void);
void func_001C332C(void);
s32 func_00102FA0(void);

typedef struct { u8 field_00[0x14]; f32 field_14; u8 field_18[4]; f32 field_1C; f32 field_20; u8 field_24[4]; f32 field_28; } S3FloatView;
typedef struct { u16 field_00; u8 field_02[6]; f32 field_08; f32 field_0C; u8 field_10[4]; f32 field_14; u8 field_18[8]; u8 field_20; } S3StateView;
extern u8 D_80197208;
extern u8 D_80219550;
extern s32 D_801F0DE0;
extern s8 D_801F3680;
extern u16 D_801F36D0;
extern u8 D_801F1038;
extern s32 g_map_unit_active_count;
extern s32 D_801F0DE8;
extern u8 D_801F365D;
extern u8 D_8018F481;
extern f32 D_801F0D98;
extern f32 D_801F0D9C;
extern f32 D_801F0DA0;
extern f32 D_801F0DA4;
extern f32 D_801F0DB8;
extern f32 D_801F0DBC;
extern f32 D_801F0DC0;

extern f32 D_801F0DC4;
extern f32 D_801F3A38;
extern void * D_801F0CA0;
extern s32 D_801F0DE4;
extern u8 D_8018F520;
extern u8 D_801F1034;
extern s32 * D_801F0D28;
extern s32 D_801F0CA8;
extern u8 D_801F0E0B;
extern u8 g_stage_clock_minute;
typedef struct { u8 value; } ClockByte;
extern struct { ClockByte hour, minute, other_hour, other_minute; } gStageMapClock;
extern u16 g_stage_clock_hour;
extern u8 D_801F0E09;
extern u8 D_80196A33;
extern s32 D_801F0D84;
extern u8 D_800E7AB9;
extern void *D_801AB850;
#define D_801AB850 ((S3StateView *)D_801AB850)
extern u8 D_800E9C15;
extern s32 D_801F3610;
extern u8 D_801936E0;
extern u16 D_801E7D62;
extern s32 D_801F0E00;
extern s32 D_801F0E04;
extern u8 D_80214A68;
extern s32 D_801E7DF4;
extern u8 g_scenario_end_active;
extern u16 D_801F36A2;
extern u8 D_801E7D60;
extern u16 * D_800C4BDC;
extern s32 D_801E7E00;
extern f32 D_801F369C;
extern u8 D_801E7DFD;
typedef struct { f32 field_00; u8 unknown_04[4]; f32 field_08; } S3StoredFloatView;
extern S3StoredFloatView D_801F3A3C;
extern f32 D_801F0D80;
extern u8 D_801E7DFC;
extern const f64 D_801EDDD0;
extern const f64 D_801EDDD8;
extern const f64 D_801EDDE0;
extern const f64 D_801EDDE8;
extern s32 D_801E7DF8;
extern s32 D_801F3658;
extern u8 D_801F0FE0;
extern u8 D_801E7E04;
extern s32 D_801F0DFC;
extern u8 D_801E7D63;
extern s32 D_80186FF0;
extern s8 D_801F0E17;
extern s8 D_801F0E16;
extern s32 D_801F3618;
extern s32 D_801F3660;
extern s32 D_80214F64;
extern u8 D_801F105F;
extern u8 D_801E7E05;
extern s32 D_801F0BC4;
typedef struct { s32 value; } ScreenCoordinate;
extern struct { ScreenCoordinate x, y; } gStageMapClockOrigin;
extern u8 *D_801F0B90;
extern u8 *D_801F36C0;
extern u8 *D_801F3614;
extern s32 *g_map_unit_ptrs[30];
typedef struct { void *entries[12]; u8 unknown30; u8 current; } S3CameraTable;
extern u8 g_scenario_resource_containers[];
extern u8 D_801E8134[];
extern void *D_801E7DE4[];
extern u8 D_800E8350[][168], D_801971F2[][25], D_80193BD1[][56], g_legion_records[][11];
extern f32 D_801F0DC8[6];
extern Date420 g_calendar_date;
extern u8 D_80214C84[];
extern SoundChannel g_bgm_sound_channel, D_800EB240;
extern u8 s102_a_icache_start[], s102_a_icache_end[], s102_a_dcache_start[], s102_a_dcache_end[], s102_a_rom_start[], s102_a_rom_end[], s102_a_dma_destination[], s102_a_bss_start[], s102_a_bss_end[];
extern u8 s102_b_icache_start[], s102_b_icache_end[], s102_b_dcache_start[], s102_b_dcache_end[], s102_b_rom_start[], s102_b_rom_end[], s102_b_dma_destination[], s102_b_bss_start[], s102_b_bss_end[];
extern u8 s102_c_icache_start[], s102_c_icache_end[], s102_c_dcache_start[], s102_c_dcache_end[], s102_c_rom_start[], s102_c_rom_end[], s102_c_dma_destination[], s102_c_bss_start[], s102_c_bss_end[];

s32 func_00102FA0(void) {
    BattleSideSource *selected_slot;
    u8 *record_index;
    f32 *vector_view;
    u8 *refresh_state;
    u8 *current_record;
    s32 *initial_state;
    f32 bounds_min_x;
    f32 bounds_min_z;
    f32 bounds_max_x;
    f32 bounds_span_x;
    f32 pan_sin_a;
    f32 pan_cos_a;
    f32 pan_sin_b;
    f32 pan_cos_b;
    f32 pan_sin_c;
    f32 pan_cos_c;
    f32 bounds_max_z;
    f32 pan_radius_z_c;
    f32 bounds_span_z;
    f32 special_span_z;
    f32 pan_radius_x_a;
    f32 pan_radius_z_a;
    f32 target_pan_angle;
    f32 pan_radius_x_b;
    f32 pan_radius_z_b;
    f32 pan_radius_x_c;
    f32 pan_origin_z_a;
    f32 pan_origin_z_b;
    f32 pan_origin_z_c;
    f32 special_span_x;
    f32 pan_offset_x_a;
    f32 pan_offset_z_a;
    f32 pan_angle_in;
    f32 pan_angle_out;
    f32 pan_offset_x_b;
    f32 pan_offset_z_b;
    f32 pan_offset_x_c;
    f32 pan_offset_z_c;
    s32 **unit_ptr_cursor;
    s32 *case200_unit_ptr;
    s32 *active_unit;
    s32 unit_flags;
    s32 dialog_wait_step;
    s32 pan_hold_timer;
    s32 hud_slide_in;
    s32 hud_slide_out;
    s32 clock_slide_in;
    s32 clock_slide_out;
    s32 cooldown_timer;
    s32 camera_move_status;
    s32 transition_flags;
    s32 exit_request_kind;
    s32 stage_id_byte;
    s32 reload_stage_id;
    s32 legion_record_offset;
    s32 hud_show_state;
    s32 unit_loop_index;
    s32 loop_active;
    s32 stage_result;
    s32 exit_code;
    s32 delay_count;
    s8 footer_active;
    s32 footer_update_needed;
    u32 current_map_state;
    u32 hud_check_state;
    u32 hud_panel_state;
    u32 clock_panel_state;
    s32 selection_check_state;
    u32 dispatch_state;
    s32 scenario_stage_id;
    u8 current_stage_id;
    u8 case22_timer;
    u8 case22_next_timer;
    u8 case1e_state_flags;
    u8 case1e_wait_timer;
    u8 hud_speed_in;
    u8 hud_speed_out;
    s32 bounds_stage_id;
    u8 loaded_stage_id;
    u8 cleared_state_flags;
    s32 next_hud_speed_in;
    s32 next_hud_speed_out;
    S3StateView *camera_cursor;
    void *dialog_unit;
    S3FloatView *cam_view_x_a;
    S3FloatView *cam_view_z_a;
    S3FloatView *cam_view_x_b;
    S3FloatView *cam_view_z_b;
    S3FloatView *cam_view_x_c;
    S3FloatView *cam_view_z_c;
    void *resource_container;
    S3FloatView *cam_origin_c;
    S3StateView *cursor_state;
    S3StateView *map_state_a;
    S3StateView *map_state_b;
    S3FloatView *cam_origin_a;
    S3FloatView *cam_init_view;
    S3FloatView *cam_origin_b;
    void *case1e_input_mask;
    S3FloatView *cam_restore_view;
    void *case22_input_mask;
    /* Pinned GCC breaks tied global allocations by declaration order.
     * Keep the record pointers before these widened halfword captures. */
    s32 case1e_buttons;
    s32 case22_buttons;
    S3StateView *map_state_tick;

    if ((D_801F0DE0 == 0x2D) && (D_801F3680 == 1)) {
        D_801F3680 = -1;
        stage_map_clear_all_unit_paths();
        selected_slot = &g_battle_side0_source;
        func_000ec838(0, (D_801F36D0 + func_001316D0(g_map_unit_ptrs[selected_slot->squad_index])) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32, (s32) D_80193BD1[D_801971F2[(*(u8 *)((s8 *)(g_map_unit_ptrs[selected_slot->squad_index]) + (4)))][0]][0], 0, 0);
    }
    if (D_801F1038 != 0) {
        func_0005c090(0x11, 0);
    }
    if (stage_is_id_3f_to_42() != 0) {
        func_0005c090(0x11, 0);
    }
    stage_result = 0;
    func_00022e60();
    if (D_801F0DE0 == 0) {
        {
            s32 i;
            for (i = 0; i < g_map_unit_active_count; i++) {
                if (*g_map_unit_ptrs[i] & 0x1000) {
                    D_801F0DE0 = 0x30;
                    D_801F0DE8 = 0;
                    D_801F365D |= 1;
                    break;
                }
            }
        }
        initial_state = &D_801F0DE0;
        if (((*initial_state) == 0) && (func_0005c110(0x24) != 0)) {
            if (stage_is_protagonist_alive() != 0) {
                stage_map_dispatch_pending_unit_requests();
                if ((*initial_state) == 0) {
                    D_801F365D = (u8) (D_801F365D | 2);
                    func_0005c090(0x24, 0);
                }
            } else {
                func_0005c090(0x24, 0);
            }
        }
    }
    current_map_state = D_801F0DE0;
    if (((current_map_state != 0x13) & (current_map_state != 0x63)) && (current_map_state != 0x29)) {
        u8 *current = &((S3CameraTable *)g_scenario_resource_containers)->current;
        resource_container = ((S3CameraTable *)g_scenario_resource_containers)->entries[*current];
        bounds_stage_id = D_8018F481;
        bounds_min_x = (*(f32 *)((s8 *)(resource_container) + (0x10)));
        D_801F0D98 = bounds_min_x;
        bounds_min_z = (*(f32 *)((s8 *)(resource_container) + (0x14)));
        D_801F0D9C = bounds_min_z;
        bounds_max_x = (*(f32 *)((s8 *)(resource_container) + (0x18)));
        D_801F0DA0 = bounds_max_x;
        bounds_max_z = (*(f32 *)((s8 *)(resource_container) + (0x1C)));
        D_801F0DA4 = bounds_max_z;
        /* Separate scaled subscripts retain the compiler address lifetimes
         * that reserve the retail frame; these are actual table accesses. */
        if (bounds_stage_id != 0x27) {
            bounds_span_x = bounds_max_x - bounds_min_x;
            bounds_span_z = bounds_max_z - bounds_min_z;
            D_801F0DB8 = bounds_min_x + ((bounds_span_x * (f32) D_801E8134[bounds_stage_id * 4 + 0]) / 256.0f);
            D_801F0DBC = bounds_min_z + ((bounds_span_z * (f32) D_801E8134[bounds_stage_id * 4 + 1]) / 256.0f);
            D_801F0DC0 = bounds_min_x + ((bounds_span_x * (f32) D_801E8134[bounds_stage_id * 4 + 2]) / 256.0f);
            D_801F0DC4 = bounds_min_z + ((bounds_span_z * (f32) D_801E8134[bounds_stage_id * 4 + 3]) / 256.0f);
        } else {
            special_span_x = bounds_max_x - bounds_min_x;
            special_span_z = bounds_max_z - bounds_min_z;
            D_801F0DB8 = (f32) (bounds_min_x + ((special_span_x * 37.0f) / 256.0f));
            D_801F0DBC = (f32) (bounds_min_z + ((special_span_z * (f32) D_801E8134[39 * 4 + 1]) / 256.0f));
            D_801F0DC0 = (f32) (bounds_min_x + ((special_span_x * 218.0f) / 256.0f));
            D_801F0DC4 = bounds_min_z + ((special_span_z * (f32) D_801E8134[39 * 4 + 3]) / 256.0f);
        }
        scenario_stage_id = D_8018F481;
        stage_id_byte = scenario_stage_id & 0xFF;
        D_801F3A38 = 1.6f;
        D_801F0CA0 = D_801E7DE4[D_801F0DE4];
        if (stage_id_byte == 13) {
            if (func_0005c110(0xE) != 0) {
                    u8 *flags = &D_8018F520;
                    *flags &= 0xFD;
            } else {
                    u8 *flags = &D_8018F520;
                    *flags |= 2;
            }
        } else if (stage_id_byte == 17) {
            if (func_0005c110(0xF) != 0) {
                    u8 *flags = &D_8018F520;
                    *flags &= 0xFD;
            } else {
                    u8 *flags = &D_8018F520;
                    *flags |= 2;
            }
        } else if (stage_id_byte == 39) {
            func_0013B64C();
        } else if (((u32)(scenario_stage_id - 0x2F) < 2U) || ((u32)(scenario_stage_id - 0x3C) < 2U)) {
            func_0013B888();
        } else if (stage_id_byte == 0x33) {
            func_0013BC5C();
        } else if ((u32)(scenario_stage_id - 0x2D) < 2U) {
            func_0013BE34();
        }
        refresh_state = &D_801F1038;
        if (*refresh_state != 0) {
            stage_site_load_records_or_refresh_occupants(0);
            os_inval_icache(s102_a_icache_start, s102_a_icache_end - s102_a_icache_start);
            os_inval_dcache(s102_a_dcache_start, s102_a_dcache_end - s102_a_dcache_start);
            func_0002de50((u32)s102_a_rom_start, s102_a_dma_destination,
                (u32)s102_a_rom_end - (u32)s102_a_rom_start);
            if (s102_a_bss_start != s102_a_bss_end) {
                bzero(s102_a_bss_start, s102_a_bss_end - s102_a_bss_start);
            }
            func_00173D50();
            *refresh_state = 0;
        } else {
            current_stage_id = D_8018F481;
            reload_stage_id = current_stage_id & 0xFF;
            if ((reload_stage_id == 0x36) && (D_801F1034 != reload_stage_id)) {
                D_801F1034 = current_stage_id;
                if (*D_801F0D28 & 0x10) {
                    D_801F0DE0 = 0x2EU;
                    D_801F0DE8 = -1;
                    D_801F0CA8 = 0x3C;
                    D_801F365D = (u8) (D_801F365D | 1);
                    os_inval_icache(s102_b_icache_start, s102_b_icache_end - s102_b_icache_start);
            os_inval_dcache(s102_b_dcache_start, s102_b_dcache_end - s102_b_dcache_start);
            func_0002de50((u32)s102_b_rom_start, s102_b_dma_destination,
                (u32)s102_b_rom_end - (u32)s102_b_rom_start);
            if (s102_b_bss_start != s102_b_bss_end) {
                bzero(s102_b_bss_start, s102_b_bss_end - s102_b_bss_start);
            }
                }
            }
            current_record = &D_801F1034;
            stage_site_load_records_or_refresh_occupants(*current_record == D_8018F481);
            loaded_stage_id = D_8018F481;
            if (*current_record != loaded_stage_id) {
                if (loaded_stage_id != 0x36) {
                    func_0005c078();
                }
                *current_record = (u8)D_8018F481;
                os_inval_icache(s102_c_icache_start, s102_c_icache_end - s102_c_icache_start);
            os_inval_dcache(s102_c_dcache_start, s102_c_dcache_end - s102_c_dcache_start);
            func_0002de50((u32)s102_c_rom_start, s102_c_dma_destination,
                (u32)s102_c_rom_end - (u32)s102_c_rom_start);
            if (s102_c_bss_start != s102_c_bss_end) {
                bzero(s102_c_bss_start, s102_c_bss_end - s102_c_bss_start);
            }
                func_001960A8();
                func_00101CE0();
                stage_deploy_initial_player_units();
                D_801F0E0B = g_stage_clock_minute;
                gStageMapClock.hour.value = (u8) g_stage_clock_hour;
                D_801F0E09 = D_80196A33;
                os_inval_icache(s102_a_icache_start, s102_a_icache_end - s102_a_icache_start);
            os_inval_dcache(s102_a_dcache_start, s102_a_dcache_end - s102_a_dcache_start);
            func_0002de50((u32)s102_a_rom_start, s102_a_dma_destination,
                (u32)s102_a_rom_end - (u32)s102_a_rom_start);
            if (s102_a_bss_start != s102_a_bss_end) {
                bzero(s102_a_bss_start, s102_a_bss_end - s102_a_bss_start);
            }
                func_000EE050();
                func_00173D50();
            }
        }
        if ((D_801F0D84 == 0) && ((u32) (D_801F0DE0 - 0x14) >= 2U)) {
            stage_map_update_cursor_input(32.0f);
        }
        record_index = &D_800E7AB9;
        stage_map_pan_camera_from_cursor(D_8018F810[D_800E8350[*record_index][0]].scale * 8.5f);
        unit_loop_index = 0;
        stage_map_update_camera_zoom();
        vector_view = D_801F0DC8 + 3;
        map_state_a = D_801AB850;
        func_000f7b70(D_8018F58C, map_state_a->field_08, map_state_a->field_0C, vector_view);
        map_state_b = D_801AB850;
        vector_view -= 3;
        loop_active = 1;
        func_000f7604(*record_index, D_8018F58C, map_state_b->field_08, map_state_b->field_0C, vector_view);
        func_001094BC();
        camera_cursor = D_801AB850;
        func_00108C1C(&camera_cursor->field_08, &camera_cursor->field_0C, 0);
        map_state_tick = D_801AB850;
        unit_ptr_cursor = g_map_unit_ptrs;
        map_state_tick->field_20 = (u8) (map_state_tick->field_20 + 1);
        stage_map_update_cursor_center_counter();
        func_0010756C();
update_next_unit:
        /* KMC barrier: preserve loop allocation notes without invariant motion.
         * The explicit backedge below still visits all 30 entries. */
        do {
            active_unit = *unit_ptr_cursor;
            if (((*active_unit & 0x21) == loop_active) && (D_801F0DE0 != 0x16) && (func_00147DA0((s32)active_unit) != 0)) {
                map_unit_clear_opposing_pursuit_and_event_slot((RuntimeUnit *)active_unit);
                *active_unit = (*active_unit & ~1) | 0x20;
                map_unit_clear_squad_deployed_flag(active_unit);
                unit_flags = *active_unit;
                if ((unit_flags & 0x200080) == 0x80) {
                    legion_record_offset = func_0012E968(active_unit) * 0xB;
                    *((u8 *)g_legion_records + legion_record_offset + 1) = (s8) (*((u8 *)g_legion_records + legion_record_offset + 1) & 0xFB);
                } else if (unit_flags & 0x200000) {
                    *active_unit = unit_flags & 0xFFDFFFFF;
                    if (unit_flags & 0x40) {
                        map_unit_detach_from_legion_on_undeploy((u32 *)active_unit);
                    }
                    stage_rebuild_character_recovery_exclusions();
                }
                func_00147BDC(active_unit);
            }
            unit_loop_index += 1;
            unit_ptr_cursor += 1;
        } while (0);
        if (unit_loop_index < 30) {
            goto update_next_unit;
        }
        if ((D_800E9C15 != 0) && (stage_map_update_route_panel_markers(D_80214C84) != 0)) {
            func_00165FC0();
        }
    }
    dispatch_state = D_801F0DE0;
    switch (dispatch_state) {
    case 0x30:
        stage_map_update_unit_pushback();
        break;
    case 0x2E:
        func_001A4270();
        break;
    case 0x0:
        if (func_0005c110(0x25) != 0) {
            D_801F0DE0 = 0x31U;
            D_801F365D = (u8) (D_801F365D | 1);
            func_0005c090(0x25, 0);
        } else {
            if ((D_801F3610 == 0) && !(D_801F365D & 2) && ((D_801936E0 == 0) || (func_001BF2A8() == 0))) {
                func_00105A6C();
            }
            stage_map_update_time_of_day_lighting(1);
            if (func_001390F0() == 0) {
                stage_map_update_idle_input_and_units();
            }
            func_0013C060();
        }
        break;
    case 0x7:
        stage_map_handle_unit_or_site_selection();
        break;
    case 0x8:
        stage_map_handle_route_cursor_selection();
        break;
    case 0x4:
        stage_result = stage_map_update_unit_command_menu();
        break;
    case 0x3:
        stage_result = stage_map_update_main_command_menu();
        break;
    case 0x9:
        stage_result = stage_map_handle_command_dialog_response();
        break;
    case 0xA:
        stage_site_return_to_map_after_panel();
        break;
    case 0x1:
        stage_map_update_route_editor();
        break;
    case 0x2:
        camera_move_status = func_0010DDB4((Func0010DDB4Transform *)D_8018F58C);
        if (camera_move_status == 0) break;
        if (camera_move_status != 0x23) break;
        {
            s32 request_word = D_801AB850->field_00;
            D_801E7D62 = 0x200;
            transition_flags = func_000f7e5c((u16)request_word, 0xF);
            D_801F0DE0 = 0x63U;
            D_801E7D62 = (u16)(D_801E7D62 | transition_flags);
        }
        break;
    case 0x5:
        func_0016E868();
        break;
    case 0xC:
        stage_map_handle_deployment_selection();
        break;
    case 0xD:
        stage_map_handle_route_formation_selection();
        break;
    case 0xE:
        stage_map_focus_on_list_selection();
        break;
    case 0x10:
        stage_map_set_legion_formation_and_reopen_menu();
        break;
    case 0x11:
        stage_result = stage_map_update_clash_dialog();
        if (stage_result != 0) {
            stage_tick_battle_attack_option_timers();
            stage_prepare_battle_clash(D_801F0E00, D_801F0E04);
            D_801F0DE8 = 0;
            D_801F0DE0 = 0U;
            D_801F365D = (u8) (D_801F365D & 0xFE);
            stage_map_save_and_clear_runtime_state();
            stage_map_copy_framebuffer();
            if (D_80214A68 != 0) {
                stage_map_release_clash_panels();
            }
            D_801F0DE0 = 0x13U;
            func_0003fd74(&g_bgm_sound_channel, 0x3C);
            D_801E7DF4 = stage_result;
            D_801F0DE8 = -1;
            D_801F365D = (u8) (D_801F365D | 1);
            stage_result = 0;
            stage_map_update_clash_transition();
        }
        break;
    case 0x14:
        func_0018BAB4();
        break;
    case 0x15:
        scenario_update_inventory_item_use();
        break;
    case 0x16:
        func_001B0F78();
        break;
    case 0x17:
        func_00191DE8();
        break;
    case 0x18:
        func_001911E8();
        break;
    case 0x23:
        scenario_handle_squad_leader_input();
        break;
    case 0x13:
        stage_result = stage_map_update_clash_transition();
        if (stage_result != 0) {
            stage_result = D_801E7DF4;
            D_801E7DF4 = 0;
        }
        break;
    case 0x1C:
        stage_result = func_001A4058();
        break;
    case 0x19:
        scenario_handle_legion_slot_input();
        break;
    case 0x1A:
        stage_map_update_site_overview();
        break;
    case 0x1B:
        scenario_end_update_sequence();
        if (g_scenario_end_active == 0) {
            s32 request_word = D_801AB850->field_00;
            D_801E7D62 = 0x300;
            transition_flags = func_000f7e5c((u16)request_word, 0xF);
            D_801F0DE0 = 0x63U;
            D_801E7D62 = (u16)(D_801E7D62 | transition_flags);
        }
        break;
    case 0x1D:
        stage_map_shift_units_on_tile_0x17();
        break;
    case 0x1E:
        case1e_state_flags = D_801F365D;
        if (case1e_state_flags & 4) {
            if (!(case1e_state_flags & 8)) {
                dialog_unit = g_map_unit_ptrs[D_801F0E00];
                stage_map_clear_all_unit_paths();
                func_000ec838(0, (D_801F36D0 + func_001316D0(dialog_unit)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32, (s32) D_80193BD1[D_801971F2[(*(u8 *)((s8 *)(dialog_unit) + (4)))][0]][0], 0, 0);
                D_801F365D = (u8) (D_801F365D | 8);
            } else if (func_000ec9ec(0) & 1) {
                stage_map_open_item_panel(D_801F36A2);
                {
                    u8 *state_flags = &D_801F365D;
                    state_flags[0] = D_801F365D & 0xF3;
                }
            }
        } else {
            case1e_wait_timer = D_801E7D60;
            dialog_wait_step = case1e_wait_timer & 0xFF;
            if (dialog_wait_step == 0) {
                D_801E7D60++;
            } else {
                if (dialog_wait_step == 0xF) {
                    case1e_input_mask = D_801F0CA0;
                    case1e_buttons = *D_800C4BDC;
                    if (((*(u16 *)((s8 *)(case1e_input_mask) + (0))) & case1e_buttons) || ((*(u16 *)((s8 *)(case1e_input_mask) + (2))) & case1e_buttons)) {
                        stage_map_close_item_panels();
                        D_801E7D60 = (u8) (D_801E7D60 + 1);
                    }
                } else {
                    D_801E7D60++;
                    if ((u32)D_801E7D60 >= 0x23U) {
                        func_00132CBC();
                        D_801E7D60 = 0U;
                        D_801F0DE0 = 0U;
                        D_801F0DE8 = 0;
                        cleared_state_flags = D_801F365D & 0xFE;
                        D_801F365D = cleared_state_flags;
                    }
                }
            }
        }
        break;
    case 0x1F: {
        f32 angle_zero = 0.0f;
        if (D_801AB850->field_14 == angle_zero) {
            if (D_801E7E00 != 0) {
                cam_view_x_a = (S3FloatView *)D_8018F58C;
                pan_sin_a = sinf(D_801F369C);
                cam_origin_a = (S3FloatView *)D_8018F58C;
                pan_radius_x_a = D_801F3A3C.field_08 - cam_origin_a->field_28;

                {
                    f32 base_coord = cam_origin_a->field_20;
                    if (pan_radius_x_a > 0.0f) {
                        pan_offset_x_a = pan_radius_x_a * pan_sin_a;
                    } else {
                        pan_offset_x_a = -pan_radius_x_a * pan_sin_a;
                    }
                    cam_view_x_a->field_14 = (f32) (base_coord + pan_offset_x_a);
                }
                cam_view_z_a = (S3FloatView *)D_8018F58C;
                pan_cos_a = func_00020bf0(D_801F369C);
                pan_origin_z_a = ((S3FloatView *)D_8018F58C)->field_28;
                pan_radius_z_a = D_801F3A3C.field_08 - pan_origin_z_a;

                if (pan_radius_z_a > 0.0f) {
                    pan_offset_z_a = pan_radius_z_a * pan_cos_a;
                } else {
                    pan_offset_z_a = -pan_radius_z_a * pan_cos_a;
                }
                {
                    s32 previous_count;
                    f32 next_coord = pan_origin_z_a + pan_offset_z_a;
                    previous_count = D_801E7E00;
                    *(f32 *)((u8 *)cam_view_z_a + 0x1C) = next_coord;
                    /* KMC barrier: preserve scalar store and count-decrement order. */
                    do {
                        D_801E7E00 = previous_count - 1;
                    } while (0);
                }
            } else {
                if (D_801E7DFD == 0) {
                    cam_init_view = (S3FloatView *)D_8018F58C;
                    D_801F3A3C.field_00 = cam_init_view->field_14;
                    D_801E7DFD = 1U;
                    D_801F3A3C.field_08 = (f32) cam_init_view->field_1C;
                }
                target_pan_angle = D_801F0D80;
                if (target_pan_angle != 0.0f) {
                    switch (D_801E7DFC) {
                    case 0:
                        if (target_pan_angle > 0.0f) {
                            pan_angle_in = (f32)((f64)D_801F369C + D_801EDDD0);
                            D_801F369C = pan_angle_in;
                            if (!(target_pan_angle <= pan_angle_in)) {
                                break;
                            }
                        } else {
                            pan_angle_in = (f32)((f64)D_801F369C - D_801EDDD8);
                            D_801F369C = pan_angle_in;
                            if (!(pan_angle_in <= target_pan_angle)) {
                                break;
                            }
                        }
                        D_801F369C = target_pan_angle;
                        goto hold_pan;
                    default:
                        if (target_pan_angle > 0.0f) {
                            pan_angle_out = (f32)((f64)D_801F369C - D_801EDDE0);
                            D_801F369C = pan_angle_out;
                            if (!(pan_angle_out <= 0.0f)) {
                                break;
                            }
                        } else {
                            pan_angle_out = (f32)((f64)D_801F369C + D_801EDDE8);
                            D_801F369C = pan_angle_out;
                            if (!(pan_angle_out >= 0.0f)) {
                                break;
                            }
                        }
                        D_801F369C = angle_zero;
                        D_801E7DFC = 0;
                        goto restore_camera;
                    }
                    cam_view_x_b = (S3FloatView *)D_8018F58C;
                    pan_sin_b = sinf(D_801F369C);
                    cam_origin_b = (S3FloatView *)D_8018F58C;
                    pan_radius_x_b = D_801F3A3C.field_08 - cam_origin_b->field_28;

                    {
                        f32 base_coord = cam_origin_b->field_20;
                        if (pan_radius_x_b > 0.0f) {
                            pan_offset_x_b = pan_radius_x_b * pan_sin_b;
                        } else {
                            pan_offset_x_b = -pan_radius_x_b * pan_sin_b;
                        }
                        cam_view_x_b->field_14 = (f32) (base_coord + pan_offset_x_b);
                    }
                    cam_view_z_b = (S3FloatView *)D_8018F58C;
                    pan_cos_b = func_00020bf0(D_801F369C);
                    pan_origin_z_b = ((S3FloatView *)D_8018F58C)->field_28;
                    pan_radius_z_b = D_801F3A3C.field_08 - pan_origin_z_b;

                    if (pan_radius_z_b > 0.0f) {
                        pan_offset_z_b = pan_radius_z_b * pan_cos_b;
                    } else {
                        pan_offset_z_b = -pan_radius_z_b * pan_cos_b;
                    }
                    cam_view_z_b->field_1C = (f32) (pan_origin_z_b + pan_offset_z_b);
                    break;
                }

hold_pan:
                cam_view_x_c = (S3FloatView *)D_8018F58C;
                pan_sin_c = sinf(D_801F369C);
                cam_origin_c = (S3FloatView *)D_8018F58C;
                pan_radius_x_c = D_801F3A3C.field_08 - cam_origin_c->field_28;

                {
                    f32 base_coord = cam_origin_c->field_20;
                    if (pan_radius_x_c > 0.0f) {
                        pan_offset_x_c = pan_radius_x_c * pan_sin_c;
                    } else {
                        pan_offset_x_c = -pan_radius_x_c * pan_sin_c;
                    }
                    cam_view_x_c->field_14 = (f32) (base_coord + pan_offset_x_c);
                }
                cam_view_z_c = (S3FloatView *)D_8018F58C;
                pan_cos_c = func_00020bf0(D_801F369C);
                pan_origin_z_c = ((S3FloatView *)D_8018F58C)->field_28;
                pan_radius_z_c = D_801F3A3C.field_08 - pan_origin_z_c;

                if (pan_radius_z_c > 0.0f) {
                    pan_offset_z_c = pan_radius_z_c * pan_cos_c;
                } else {
                    pan_offset_z_c = -pan_radius_z_c * pan_cos_c;
                }
                pan_hold_timer = D_801E7DF8;
                cam_view_z_c->field_1C = (f32) (pan_origin_z_c + pan_offset_z_c);
                if (pan_hold_timer != 0) {
                    D_801E7DF8 = (s32) (pan_hold_timer - 1);
                    break;
                }
                D_801E7DF8 = 0xA;
                func_0003fb94(&D_800EB240, 0x28A);
                func_0005c090(D_801F0E00, 1);
                func_000ecabc(D_801F0E04);
                if (D_801F0D80 != 0.0f) {
                    D_801E7DFC = 1U;
                    D_801E7E00 = 0x1E;
                    break;
                }

restore_camera:
                {
                    /* Pinned GCC schedules component and scalar lvalues
                     * differently. Retain these snapshots and scalar stores. */
                    f32 stored_first;
                    f32 stored_second;
                    s32 stored_flags;
                    cam_restore_view = (S3FloatView *)D_8018F58C;
                    stored_first = D_801F3A3C.field_00;
                    stored_flags = D_801F365D;
                    D_801F0DE0 = 0U;
                    D_801F0DE8 = 0;
                    *(f32 *)((u8 *)cam_restore_view + 0x14) = stored_first;
                    stored_second = D_801F3A3C.field_08;
                    D_801E7DFD = 0U;
                    /* KMC barrier: keep flag write before final coordinate store. */
                    do {
                        D_801F365D = stored_flags & 0xFE;
                    } while (0);
                    *(f32 *)((u8 *)cam_restore_view + 0x1C) = stored_second;
                }
            }
        }
        break;
    }
    case 0x20:
        scenario_update_options_menu();
        if (D_80219550 == 0) {
            D_801F0DE0 = 3U;
            D_801F3658 = -1;
            D_801F0DE8 = 0;
            D_801F0FE0 = 3;
            D_801F365D = (u8) (D_801F365D | 1);
            if (func_00131660() != 0) {
                D_801F0FE0 = (u8) (D_801F0FE0 + 1);
            }
        }
        break;
    case 0x22:
        case22_timer = D_801E7E04;
        if (case22_timer == 0) {
            case22_input_mask = D_801F0CA0;
            case22_buttons = *D_800C4BDC;
            if (((*(u16 *)((s8 *)(case22_input_mask) + (0))) & case22_buttons) || ((*(u16 *)((s8 *)(case22_input_mask) + (2))) & case22_buttons)) {
                func_00177ED0();
                D_801E7E04 = 0xAU;
            }
        } else {
            case22_next_timer = case22_timer - 1;
            D_801E7E04 = case22_next_timer;
            if (!(case22_next_timer & 0xFF)) {
                func_0017828C();
                D_801F0DFC = 0;
                D_801F0DE0 = 0U;
                {
                    u8 *state_flags = &D_801F365D;
                    state_flags[0] = D_801F365D & 0xFE;
                }
            }
        }
        break;
    case 0x24:
        func_0019BDD4();
        break;
    case 0x25:
        scenario_handle_site_item_exchange();
        break;
    case 0x26:
        stage_site_return_to_unit_menu_after_panel();
        break;
    case 0x27:
        stage_map_handle_site_legion_editor_input();
        break;
    case 0x28:
        scenario_handle_site_member_exchange();
        break;
    case 0x29:
        func_001782C0();
        break;
    case 0x2A:
        func_0016F990();
        break;
    case 0x2B:
        func_0016FA90();
        break;
    case 0x2D:
        stage_map_finish_text_dialog();
        break;
    case 0x2F:
        stage_map_wait_for_overview_panel_close();
        break;
    case 0x31:
        stage_map_update_hq_event_dialog();
        break;
    case 0x63:
        if (D_800E8350[D_801E7D63][15] & 1) {
            if (D_801F365D & 2) {
                func_0005c090(0x12, 1);
            } else {
                func_0005c090(0x12, 0);
            }
            exit_request_kind = D_801E7D62 & 0xFF00;
            switch (exit_request_kind) {
            case 0x100:
                D_801F0DE0 = 3U;
                stage_result = 2;
                stage_map_save_and_clear_runtime_state();
                exit_code = 2;
                goto request_result;
            case 0x200:
                D_801F0DE0 = 0U;
                stage_result = 3;
                func_00118644(D_801F0E00, D_801F0E04);
                case200_unit_ptr = g_map_unit_ptrs[D_801F0E00];
                *case200_unit_ptr |= 0x10000000;
                stage_map_save_and_clear_runtime_state();
                exit_code = 3;
                goto request_result;
            case 0x300:
                D_801F0DE0 = 0x1BU;
                D_801F1034 = 0xFFU;
                stage_map_save_and_clear_runtime_state();
                if (func_00131984() != 0) {
                    delay_count = 4;
                    do {
                        delay_count -= 1;
                    } while (delay_count >= 0);
                    g_legion_records[0][0] = 1;
                    g_legion_records[0][1] = 1;
                    g_legion_records[0][2] = 0;
                    g_legion_records[0][3] = 0xFF;
                    g_legion_records[0][4] = 0xFF;
                    g_legion_records[0][5] = 0xFF;
                    g_legion_records[0][6] = 0xFF;
                    g_legion_records[0][7] = 0;
                    g_legion_records[0][8] = 1;
                    g_legion_records[0][9] = D_80197208;
                    g_legion_records[0][10] = 0xA;
                }
                stage_cleanup_post_stage_player_army();
                calendar_increment_day(&g_calendar_date);
                if (func_0004813C(0x20) != 0) {
                    D_80186FF0 = -1;
                    stage_result = 4;
                    stage_update_day_night_class_forms(3);
                } else {
                    D_80186FF0 = -1;
                    stage_result = -2;
                }
                break;
            case 0x400:
                if (((func_0005c110(0x11) != 0) && (func_0004813C(0x20) != 0)) || (stage_is_id_3f_to_42() != 0)) {
                    D_801F1034 = 0xFFU;
                }
                stage_map_save_and_clear_runtime_state();
                D_80186FF0 = -1;
                if (stage_is_id_3f_to_42() == 0) {
                    if (func_0005c110(0x11) != 0) {
                        stage_result = -2;
                        calendar_increment_day(&g_calendar_date);
                        stage_update_day_night_class_forms(3);
                    } else {
                        stage_result = D_80186FF0;
                    }
                } else {
                    stage_result = -2;
                }
                if ((func_0005c110(0x11) != 0) && (func_0004813C(0x20) != 0)) {
                    D_80186FF0 = -1;
                    stage_result = 4;
                }
                break;
            case 0x500:
                D_801F0DE0 = 4U;
                stage_result = 5;
                stage_map_save_and_clear_runtime_state();
                exit_code = 5;
request_result:
                D_80186FF0 = exit_code;
                break;
            }
        }
        break;
    }
    if (D_801F0DE0 != 0x13) {
        if (D_801F0DE0 != 0xC) {
            s32 footer_state = D_801F3658;
            /* KMC barrier: keep word snapshot ahead of flag read and reload global for call. */
            do {
                footer_update_needed = D_801F0E17;
                footer_active = 1;
                if (footer_state != -1) {
                    footer_update_needed = 1;
                } else {
                    footer_active = 0;
                }
                D_801F0E16 = footer_active;
                D_801F0E17 = footer_update_needed;
                if (footer_update_needed != 0) {
                    stage_map_update_squad_summary_panels((s32) footer_active, D_801F3658);
                }
            } while (0);
        }
        func_001361FC(D_801F3618, D_801F3660);
    }
    if (D_80214F64 != 0) {
        stage_map_animate_site_overview_strips();
    }
    hud_check_state = D_801F0DE0;
    hud_show_state = 0;
    switch (hud_check_state) {
    case 2:
        if (stage_map_get_waypoint_camera_action() == 0) {
            break;
        }
    case 1:
    case 7:
    case 8:
    case 13:
    case 14:
    case 42:
        hud_show_state = 1;
        break;
    }
    if ((D_801F105F == 1) && ((hud_panel_state = D_801F0DE0, hud_panel_state == 0) || ((hud_panel_state == 0x1A) && (D_80214F64 >= 6)) || ((hud_show_state & 0xFF) != 0))) {
        hud_speed_in = D_801E7E05;
        if (!(hud_speed_in & 0x80)) {
            next_hud_speed_in = 0x8F;
        } else if ((u32)(hud_speed_in & 0xF) < 0xAU) {
            next_hud_speed_in = 0x8A;
        } else {
            next_hud_speed_in = hud_speed_in - 1;
        }
        {
            u8 *step_state = &D_801E7E05;
            step_state[0] = next_hud_speed_in;
        }
        /* KMC barrier: retain address formation after preceding byte write. */
        do {
            s32 *field_view = &D_801F0BC4;
            hud_slide_in = *field_view + (D_801E7E05 & 0xF);
            *field_view = hud_slide_in;
            if (hud_slide_in >= 0x19) {
                *field_view = 0x18;
            }
        } while (0);
    } else {
        hud_speed_out = D_801E7E05;
        if (hud_speed_out & 0x80) {
            next_hud_speed_out = 0xF;
        } else if ((u32)(hud_speed_out & 0xF) < 0xAU) {
            next_hud_speed_out = 0xA;
        } else {
            next_hud_speed_out = hud_speed_out - 1;
        }
        {
            u8 *step_state = &D_801E7E05;
            step_state[0] = next_hud_speed_out;
        }
        /* KMC barrier: retain address formation after preceding byte write. */
        do {
            s32 *field_view = &D_801F0BC4;
            hud_slide_out = *field_view - (D_801E7E05 & 0xF);
            *field_view = hud_slide_out;
            if (hud_slide_out < -0x68) {
                *field_view = -0x68;
            }
        } while (0);
    }
    clock_panel_state = D_801F0DE0;
    if (((clock_panel_state == 0) && ((cursor_state = D_801AB850, (cursor_state->field_08 <= 220.0f)) || (cursor_state->field_0C >= 100.0f))) || ((clock_panel_state == 0x1A) && (D_80214F64 >= 6))) {
        s32 *field_view = &gStageMapClockOrigin.x.value;
        clock_slide_in = *field_view - 5;
        *field_view = clock_slide_in;
        if (clock_slide_in < 0xEB) {
            *field_view = 0xEB;
        }
    } else {
        s32 *field_view = &gStageMapClockOrigin.x.value;
        clock_slide_out = *field_view + 5;
        *field_view = clock_slide_out;
        if (clock_slide_out >= 0x14B) {
            *field_view = 0x14A;
        }
    }
    selection_check_state = D_801F0DE0;
    switch (selection_check_state) {
    case 2:
        if (stage_map_get_waypoint_camera_action() == 0) {
            break;
        }
    case 8:
    case 13:
    case 1:
        if (D_801F3658 != -1) {
            func_00114C40();
        }
        break;
    }
    if (D_801936E0 != 0) {
        func_001C332C();
    }
    if (stage_result != 0) {
        if (stage_result != 2) {
            func_0003fcfc();
        }
        stage_map_free_framebuffer_copy();
        func_00113C60();
        resource_free(D_801F0B90);
        resource_free(D_801F36C0);
        resource_free(D_801F3614);
        boot_command_stream_resource_node_dispatch(0x0218E9B4U, -0x11);
        boot_command_stream_resource_node_dispatch(0x02093576U, -0x11);
        boot_command_stream_resource_node_dispatch(0x021AF9F8U, -0x11);
        stage_map_free_shared_sprite_textures();
        panel_destroy_all();
        stage_map_free_squad_display();
        stage_map_release_timed_indicator();
        func_00132CBC();
        story_event_free_programs();
    }
    if (D_801F0DE0 != 0x30) {
        cooldown_timer = D_801F0D84;
        if (cooldown_timer != 0) {
            D_801F0D84 = (s32) (cooldown_timer - 1);
        }
    }
    return stage_result;
}
