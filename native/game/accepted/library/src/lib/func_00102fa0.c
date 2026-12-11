#include "game/battle_clash.h"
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
typedef float f32;
typedef double f64;
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void *func_800712C4(void *);
void func_80090010(void*,s32);
void func_800900C0(void*,s32);
f32 func_800907F0(f32);
extern u32 func_80092A60(void);
f32 func_80092DB0(f32);
void func_80093380(void*,s32);
void func_8009DA50(u32 rom_address, u8 *destination, u32 bytes);
void func_800EA604(SoundChannel *channel, s32 request);
void func_800EA76C(void);
void func_800EA7E4(SoundChannel *channel, s32 gain);
typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date420;
s32 func_8016C5BC(Date420 *date);
void func_801707F4(void);
s32 func_8017223C(s32);
void func_8017BED4(void);
void func_80186178(void);
void func_80186190(s32,s32);
s32 func_80186210(s32);
void func_8019FD5C(s32);
void func_801A12F0(void);
s32 func_801AB0FC(u16,s32);
void func_801AD5A0(void);
void func_801B132C(void);
void func_801B2E2C(void);
void func_801B44DC(void*,void*,s32);
void func_801B4D7C(void);
s32 func_801B8D10(void);
s32 func_801B9674(void*);
void func_801BECD0(f32);
void func_801BEF54(void);
void func_801BF2F0(void);
void func_801BF520(void);
void func_801C0500(void);
void func_801C3F04(s32,s32);
void func_801C3F8C(s32,s32);
void func_801C45CC(s32*);
void func_801C6CF0(void);
void func_801C70FC(void);
s32 func_801C8C78(void);
void func_801C9AA4(void);
s32 func_801C9DD4(void);
void func_801CB940(void);
void func_801CBB40(void);
void func_801CBBC8(void);
void func_801CBCC8(void);
void func_801CBE18(void);
void func_801CC058(void);
void func_801CC180(void);
void func_801CC254(void);
void func_801D30F0(s32);
void func_801D4740(void);
void func_801D5A60(void);
void func_801D5E34(s32*);
s32 func_801DA228(s32*);
void func_801DB718(s32);
s32 func_801DC054(void);
void func_801DC094(void);
void func_801DC910(void);
void func_801DCCC4(void);
s32 func_801DCF20(void);
s32 func_801DD244(void);
void func_801DD530(void);
void func_801DDDA8(void);
void func_801DE440(u16);
void func_801DE57C(void);
void func_801DFF50(void);
void func_801DFF80(void);
void func_801E16F4(void);
s32 func_801E49B0(void);
s32 func_801E55A8(void);
void func_801E6F0C(void);
void func_801E7148(void);
void func_801E751C(void);
void func_801E76F4(void);
void func_801E7920(void);
void func_801F69FC(s32*);
s32 func_801F6BC0(s32*);
void func_8020E9E0(void);
void func_8020EA18(void);
void func_80214F80(void);
void func_8021533C(void);
void func_80215370(void);
void func_802156D4(void);
void func_80215C18(void);
s32 func_802163B8(void);
void func_802165D0(void);
void func_80216CFC(void);
void func_80216D38(void);
void func_80216E30(void);
void func_80217068(void);
void func_8021764C(void);
s32 func_80217670(void);
void func_80217BC4(void);
void func_80217C68(void);
void func_80217ED4(void);
void func_80218140(void);
void func_80218FC8(void);
void func_8021903C(void);
void func_80219574(void);
void func_8021AE28(void);
void func_8021AFD8(void);
void func_8021B08C(void);
void func_8021D828(void);
void func_8021E950(void);
void func_8021EA50(void);
s32 func_80226198(void);
void func_8022A86C(void);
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
extern u8 D_801E81D3;
extern u8 D_801E81D1;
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
extern s8 D_801F0E0A;
extern u16 g_stage_clock_hour;
extern u8 D_801F0E09;
extern u8 D_80196A33;
extern s32 D_801F0D84;
extern u8 D_800E7AB9;
extern S3StateView *D_801AB850;
extern S3FloatView *D_8018F58C;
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
extern f64 D_801EDDD0;
extern f64 D_801EDDD8;
extern f64 D_801EDDE0;
extern f64 D_801EDDE8;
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
extern s32 D_801F3608;
extern u8 *D_801F0B90;
extern u8 *D_801F36C0;
extern u8 *D_801F3614;
extern s32 *g_map_unit_ptrs[30];
typedef struct { void *entries[12]; u8 unknown30; u8 current; } S3CameraTable;
extern S3CameraTable g_scenario_resource_containers;
extern u8 D_801E8134[];
extern void *D_801E7DE4[];
extern u8 D_800E8350[][168], D_801971F2[][25], D_80193BD1[][56], g_legion_records[][11];
extern f32 D_8018F814[][3];
extern f32 D_801F0DC8[6];
extern Date420 g_calendar_date;
extern u8 D_80214C84[], g_bgm_sound_channel[], D_800EB240[];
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
        func_801DC910();
        selected_slot = &g_battle_side0_source;
        func_8019FAD8(0, (D_801F36D0 + func_801DCF90(g_map_unit_ptrs[selected_slot->squad_index])) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32, (s32) D_80193BD1[D_801971F2[(*(u8 *)((s8 *)(g_map_unit_ptrs[selected_slot->squad_index]) + (4)))][0]][0], 0, 0);
    }
    if (D_801F1038 != 0) {
        func_80186190(0x11, 0);
    }
    if (func_801DC054() != 0) {
        func_80186190(0x11, 0);
    }
    stage_result = 0;
    func_80092A60();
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
        if (((*initial_state) == 0) && (func_80186210(0x24) != 0)) {
            if (func_801E55A8() != 0) {
                func_801C2B70();
                if ((*initial_state) == 0) {
                    D_801F365D = (u8) (D_801F365D | 2);
                    func_80186190(0x24, 0);
                }
            } else {
                func_80186190(0x24, 0);
            }
        }
    }
    current_map_state = D_801F0DE0;
    if (((current_map_state != 0x13) & (current_map_state != 0x63)) && (current_map_state != 0x29)) {
        resource_container = g_scenario_resource_containers.entries[g_scenario_resource_containers.current];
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
            D_801F0DBC = (f32) (bounds_min_z + ((special_span_z * (f32) D_801E81D1) / 256.0f));
            D_801F0DC0 = (f32) (bounds_min_x + ((special_span_x * 218.0f) / 256.0f));
            D_801F0DC4 = bounds_min_z + ((special_span_z * (f32) D_801E81D3) / 256.0f);
        }
        scenario_stage_id = D_8018F481;
        stage_id_byte = scenario_stage_id & 0xFF;
        D_801F3A38 = 1.6f;
        D_801F0CA0 = D_801E7DE4[D_801F0DE4];
        if (stage_id_byte == 13) {
            if (func_80186210(0xE) != 0) goto s3_clear_flag;
            goto s3_set_flag;
        } else if (stage_id_byte == 17) {
            if (func_80186210(0xF) != 0) {
s3_clear_flag:
                {
                    u8 *flags = &D_8018F520;
                    *flags &= 0xFD;
                }
            } else {
s3_set_flag:
                {
                    u8 *flags = &D_8018F520;
                    *flags |= 2;
                }
            }
        } else if (stage_id_byte == 39) {
            func_801E6F0C();
        } else if (((u32)(scenario_stage_id - 0x2F) < 2U) || ((u32)(scenario_stage_id - 0x3C) < 2U)) {
            func_801E7148();
        } else if (stage_id_byte == 0x33) {
            func_801E751C();
        } else if ((u32)(scenario_stage_id - 0x2D) < 2U) {
            func_801E76F4();
        }
        refresh_state = &D_801F1038;
        if (*refresh_state != 0) {
            func_801D30F0(0);
            func_800900C0(s102_a_icache_start, s102_a_icache_end - s102_a_icache_start);
            func_80090010(s102_a_dcache_start, s102_a_dcache_end - s102_a_dcache_start);
            func_8009DA50((u32)s102_a_rom_start, s102_a_dma_destination,
                (u32)s102_a_rom_end - (u32)s102_a_rom_start);
            if (s102_a_bss_start != s102_a_bss_end) {
                func_80093380(s102_a_bss_start, s102_a_bss_end - s102_a_bss_start);
            }
            func_80216E30();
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
                    func_800900C0(s102_b_icache_start, s102_b_icache_end - s102_b_icache_start);
            func_80090010(s102_b_dcache_start, s102_b_dcache_end - s102_b_dcache_start);
            func_8009DA50((u32)s102_b_rom_start, s102_b_dma_destination,
                (u32)s102_b_rom_end - (u32)s102_b_rom_start);
            if (s102_b_bss_start != s102_b_bss_end) {
                func_80093380(s102_b_bss_start, s102_b_bss_end - s102_b_bss_start);
            }
                }
            }
            current_record = &D_801F1034;
            func_801D30F0(*current_record == D_8018F481);
            loaded_stage_id = D_8018F481;
            if (*current_record != loaded_stage_id) {
                if (loaded_stage_id != 0x36) {
                    func_80186178();
                }
                *current_record = (u8)D_8018F481;
                func_800900C0(s102_c_icache_start, s102_c_icache_end - s102_c_icache_start);
            func_80090010(s102_c_dcache_start, s102_c_dcache_end - s102_c_dcache_start);
            func_8009DA50((u32)s102_c_rom_start, s102_c_dma_destination,
                (u32)s102_c_rom_end - (u32)s102_c_rom_start);
            if (s102_c_bss_start != s102_c_bss_end) {
                func_80093380(s102_c_bss_start, s102_c_bss_end - s102_c_bss_start);
            }
                func_80215C18();
                func_801AD5A0();
                func_801DC094();
                D_801F0E0B = g_stage_clock_minute;
                D_801F0E0A = (s8) g_stage_clock_hour;
                D_801F0E09 = D_80196A33;
                func_800900C0(s102_a_icache_start, s102_a_icache_end - s102_a_icache_start);
            func_80090010(s102_a_dcache_start, s102_a_dcache_end - s102_a_dcache_start);
            func_8009DA50((u32)s102_a_rom_start, s102_a_dma_destination,
                (u32)s102_a_rom_end - (u32)s102_a_rom_start);
            if (s102_a_bss_start != s102_a_bss_end) {
                func_80093380(s102_a_bss_start, s102_a_bss_end - s102_a_bss_start);
            }
                func_801A12F0();
                func_80216E30();
            }
        }
        if ((D_801F0D84 == 0) && ((u32) (D_801F0DE0 - 0x14) >= 2U)) {
            func_801BE4C0(32.0f);
        }
        record_index = &D_800E7AB9;
        func_801BECD0(D_8018F814[D_800E8350[*record_index][0]][0] * 8.5f);
        unit_loop_index = 0;
        func_801BEF54();
        vector_view = D_801F0DC8 + 3;
        map_state_a = D_801AB850;
        func_801AAE10((CamF63 *)D_8018F58C, map_state_a->field_08, map_state_a->field_0C, vector_view);
        map_state_b = D_801AB850;
        vector_view -= 3;
        loop_active = 1;
        func_801AA8A4(*record_index, D_8018F58C, map_state_b->field_08, map_state_b->field_0C, vector_view);
        func_801B4D7C();
        camera_cursor = D_801AB850;
        func_801B44DC(&camera_cursor->field_08, &camera_cursor->field_0C, 0);
        map_state_tick = D_801AB850;
        unit_ptr_cursor = g_map_unit_ptrs;
        map_state_tick->field_20 = (u8) (map_state_tick->field_20 + 1);
        func_801BF2F0();
        func_801B2E2C();
s3_unit_loop:
        /* KMC barrier: preserve loop allocation notes without invariant motion.
         * The explicit backedge below still visits all 30 entries. */
        do {
            active_unit = *unit_ptr_cursor;
            if (((*active_unit & 0x21) == loop_active) && (D_801F0DE0 != 0x16) && (func_801F6BC0(active_unit) != 0)) {
                func_801C45CC(active_unit);
                *active_unit = (*active_unit & ~1) | 0x20;
                func_801D51D8(active_unit);
                unit_flags = *active_unit;
                if ((unit_flags & 0x200080) == 0x80) {
                    legion_record_offset = func_801DA228(active_unit) * 0xB;
                    *((u8 *)g_legion_records + legion_record_offset + 1) = (s8) (*((u8 *)g_legion_records + legion_record_offset + 1) & 0xFB);
                } else if (unit_flags & 0x200000) {
                    *active_unit = unit_flags & 0xFFDFFFFF;
                    if (unit_flags & 0x40) {
                        func_801D5E34(active_unit);
                    }
                    func_801D4740();
                }
                func_801F69FC(active_unit);
            }
            unit_loop_index += 1;
            unit_ptr_cursor += 1;
        } while (0);
        if (unit_loop_index < 30) goto s3_unit_loop;
        if ((D_800E9C15 != 0) && (func_8020E6C8(D_80214C84) != 0)) {
            func_80214F80();
        }
    }
    dispatch_state = D_801F0DE0;
    switch (dispatch_state) {
    case 0x30:
        func_801CC180();
        break;
    case 0x2E:
        func_802165D0();
        break;
    case 0x0:
        if (func_80186210(0x25) != 0) {
            D_801F0DE0 = 0x31U;
            D_801F365D = (u8) (D_801F365D | 1);
            func_80186190(0x25, 0);
        } else {
            if ((D_801F3610 == 0) && !(D_801F365D & 2) && ((D_801936E0 == 0) || (func_80226198() == 0))) {
                func_801B132C();
            }
            func_801B0D58(1);
            if (func_801E49B0() == 0) {
                func_801C6CF0();
            }
            func_801E7920();
        }
        break;
    case 0x7:
        func_801C70FC();
        break;
    case 0x8:
        func_801C79D4();
        break;
    case 0x4:
        stage_result = func_801C8188();
        break;
    case 0x3:
        stage_result = func_801C8C78();
        break;
    case 0x9:
        stage_result = func_801CA010();
        break;
    case 0xA:
        func_80216CFC();
        break;
    case 0x1:
        func_801CAF68();
        break;
    case 0x2:
        camera_move_status = func_801B9674(D_8018F58C);
        if (camera_move_status == 0) break;
        if (camera_move_status != 0x23) break;
        {
            s32 request_word = D_801AB850->field_00;
            D_801E7D62 = 0x200;
            transition_flags = func_801AB0FC(request_word, 0xF);
            D_801F0DE0 = 0x63U;
            D_801E7D62 = (u16)(D_801E7D62 | transition_flags);
        }
        break;
    case 0x5:
        func_8021D828();
        break;
    case 0xC:
        func_801CB940();
        break;
    case 0xD:
        func_801CBBC8();
        break;
    case 0xE:
        func_801CBCC8();
        break;
    case 0x10:
        func_801CBB40();
        break;
    case 0x11:
        stage_result = func_801C9DD4();
        if (stage_result != 0) {
            func_801DCCC4();
            func_801C3F8C(D_801F0E00, D_801F0E04);
            D_801F0DE8 = 0;
            D_801F0DE0 = 0U;
            D_801F365D = (u8) (D_801F365D & 0xFE);
            func_801C9AA4();
            func_801DFF50();
            if (D_80214A68 != 0) {
                func_8020EA18();
            }
            D_801F0DE0 = 0x13U;
            func_800EA7E4((SoundChannel *)g_bgm_sound_channel, 0x3C);
            D_801E7DF4 = stage_result;
            D_801F0DE8 = -1;
            D_801F365D = (u8) (D_801F365D | 1);
            stage_result = 0;
            func_80217670();
        }
        break;
    case 0x14:
        func_80217ED4();
        break;
    case 0x15:
        func_8021CD60();
        break;
    case 0x16:
        func_8021CC68();
        break;
    case 0x17:
        func_80217C68();
        break;
    case 0x18:
        func_80217068();
        break;
    case 0x23:
        func_8021903C();
        break;
    case 0x13:
        stage_result = func_80217670();
        if (stage_result != 0) {
            stage_result = D_801E7DF4;
            D_801E7DF4 = 0;
        }
        break;
    case 0x1C:
        stage_result = func_802163B8();
        break;
    case 0x19:
        func_80217BC4();
        break;
    case 0x1A:
        func_8021764C();
        break;
    case 0x1B:
        func_802156D4();
        if (g_scenario_end_active == 0) {
            s32 request_word = D_801AB850->field_00;
            D_801E7D62 = 0x300;
            transition_flags = func_801AB0FC(request_word, 0xF);
            D_801F0DE0 = 0x63U;
            D_801E7D62 = (u16)(D_801E7D62 | transition_flags);
        }
        break;
    case 0x1D:
        func_801CBE18();
        break;
    case 0x1E:
        case1e_state_flags = D_801F365D;
        if (case1e_state_flags & 4) {
            if (!(case1e_state_flags & 8)) {
                dialog_unit = g_map_unit_ptrs[D_801F0E00];
                func_801DC910();
                func_8019FAD8(0, (D_801F36D0 + func_801DCF90(dialog_unit)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32, (s32) D_80193BD1[D_801971F2[(*(u8 *)((s8 *)(dialog_unit) + (4)))][0]][0], 0, 0);
                D_801F365D = (u8) (D_801F365D | 8);
            } else if (func_8019FC8C(0) & 1) {
                func_801DE440(D_801F36A2);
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
                        func_801DDDA8();
                        D_801E7D60 = (u8) (D_801E7D60 + 1);
                    }
                } else {
                    D_801E7D60++;
                    if ((u32)D_801E7D60 >= 0x23U) {
                        func_801DE57C();
                        D_801E7D60 = 0U;
                        D_801F0DE0 = 0U;
                        D_801F0DE8 = 0;
                        cleared_state_flags = D_801F365D & 0xFE;
block_187:
                        D_801F365D = cleared_state_flags;
                    }
                }
            }
        }
        break;
    case 0x1F:
        {
        f32 angle_zero = 0.0f;
        if (D_801AB850->field_14 == angle_zero) {
            if (D_801E7E00 != 0) {
                cam_view_x_a = D_8018F58C;
                pan_sin_a = func_80092DB0(D_801F369C);
                cam_origin_a = D_8018F58C;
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
                cam_view_z_a = D_8018F58C;
                pan_cos_a = func_800907F0(D_801F369C);
                pan_origin_z_a = D_8018F58C->field_28;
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
                    cam_init_view = D_8018F58C;
                    D_801F3A3C.field_00 = cam_init_view->field_14;
                    D_801E7DFD = 1U;
                    D_801F3A3C.field_08 = (f32) cam_init_view->field_1C;
                }
                target_pan_angle = D_801F0D80;
                if (target_pan_angle != 0.0f) {
                    if (D_801E7DFC == 0) {
                        if (target_pan_angle > 0.0f) {
                            pan_angle_in = (f32)((f64)D_801F369C + D_801EDDD0);
                            D_801F369C = pan_angle_in;
                            if (target_pan_angle <= pan_angle_in) {
                                D_801F369C = target_pan_angle;
                                goto block_167;
                            }
                        } else {
                            pan_angle_in = (f32)((f64)D_801F369C - D_801EDDD8);
                            D_801F369C = pan_angle_in;
                            if (pan_angle_in <= target_pan_angle) {
                                D_801F369C = target_pan_angle;
                                goto block_167;
                            }
                        }
                        goto block_160;
                    }
                    if (target_pan_angle > 0.0f) {
                        pan_angle_out = (f32)((f64)D_801F369C - D_801EDDE0);
                        D_801F369C = pan_angle_out;
                        if (!(pan_angle_out <= 0.0f)) goto block_160;
                    } else {
                        pan_angle_out = (f32)((f64)D_801F369C + D_801EDDE8);
                        D_801F369C = pan_angle_out;
                        if (!(pan_angle_out >= 0.0f)) goto block_160;
                    }
stop_angle:
                    D_801F369C = angle_zero;
                    D_801E7DFC = 0;
                    goto block_177;
block_160:
                    cam_view_x_b = D_8018F58C;
                pan_sin_b = func_80092DB0(D_801F369C);
                    cam_origin_b = D_8018F58C;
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
                    cam_view_z_b = D_8018F58C;
                pan_cos_b = func_800907F0(D_801F369C);
                    pan_origin_z_b = D_8018F58C->field_28;
                    pan_radius_z_b = D_801F3A3C.field_08 - pan_origin_z_b;

                    if (pan_radius_z_b > 0.0f) {
                        pan_offset_z_b = pan_radius_z_b * pan_cos_b;
                    } else {
                        pan_offset_z_b = -pan_radius_z_b * pan_cos_b;
                    }
                    cam_view_z_b->field_1C = (f32) (pan_origin_z_b + pan_offset_z_b);
                } else {
block_167:
                    cam_view_x_c = D_8018F58C;
                pan_sin_c = func_80092DB0(D_801F369C);
                    cam_origin_c = D_8018F58C;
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
                    cam_view_z_c = D_8018F58C;
                pan_cos_c = func_800907F0(D_801F369C);
                    pan_origin_z_c = D_8018F58C->field_28;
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
                    } else {
                        D_801E7DF8 = 0xA;
                        func_800EA604((SoundChannel *)D_800EB240, 0x28A);
                        func_80186190(D_801F0E00, 1);
                        func_8019FD5C(D_801F0E04);
                        if (D_801F0D80 != 0.0f) {
                            D_801E7DFC = 1U;
                            D_801E7E00 = 0x1E;
                        } else {
block_177:
                            {
                            /* Pinned GCC schedules component and scalar lvalues
                             * differently. Retain these snapshots and scalar stores. */
                            f32 stored_first;
                            f32 stored_second;
                            s32 stored_flags;
                            cam_restore_view = D_8018F58C;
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
                }
            }
        }
        break;
        }
    case 0x20:
        func_80214F80();
        if (D_80219550 == 0) {
            D_801F0DE0 = 3U;
            D_801F3658 = -1;
            D_801F0DE8 = 0;
            D_801F0FE0 = 3;
            D_801F365D = (u8) (D_801F365D | 1);
            if (func_801DCF20() != 0) {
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
                func_80214F80();
                D_801E7E04 = 0xAU;
            }
        } else {
            case22_next_timer = case22_timer - 1;
            D_801E7E04 = case22_next_timer;
            if (!(case22_next_timer & 0xFF)) {
                func_8021533C();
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
        func_80219574();
        break;
    case 0x25:
        func_8021AE28();
        break;
    case 0x26:
        func_80216D38();
        break;
    case 0x27:
        func_8021AFD8();
        break;
    case 0x28:
        func_8021B08C();
        break;
    case 0x29:
        func_80215370();
        break;
    case 0x2A:
        func_8021E950();
        break;
    case 0x2B:
        func_8021EA50();
        break;
    case 0x2D:
        func_801CC058();
        break;
    case 0x2F:
        func_80218FC8();
        break;
    case 0x31:
        func_801CC254();
        break;
    case 0x63:
        if (D_800E8350[D_801E7D63][15] & 1) {
            if (D_801F365D & 2) {
                func_80186190(0x12, 1);
            } else {
                func_80186190(0x12, 0);
            }
            exit_request_kind = D_801E7D62 & 0xFF00;
            switch (exit_request_kind) {
            case 0x100:
                D_801F0DE0 = 3U;
                stage_result = 2;
                func_801C9AA4();
                exit_code = 2;
                goto request_result;
            case 0x200:
                D_801F0DE0 = 0U;
                stage_result = 3;
                func_801C3F04(D_801F0E00, D_801F0E04);
                case200_unit_ptr = g_map_unit_ptrs[D_801F0E00];
                *case200_unit_ptr |= 0x10000000;
                func_801C9AA4();
                exit_code = 3;
                goto request_result;
            case 0x300:
                D_801F0DE0 = 0x1BU;
                D_801F1034 = 0xFFU;
                func_801C9AA4();
                if (func_801DD244() != 0) {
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
                func_801D5A60();
                func_8016C5BC(&g_calendar_date);
                if (func_8017223C(0x20) != 0) {
                    D_80186FF0 = -1;
                    stage_result = 4;
                    func_801DB718(3);
                } else {
                    D_80186FF0 = -1;
                    stage_result = -2;
                }
                break;
            case 0x400:
                if (((func_80186210(0x11) != 0) && (func_8017223C(0x20) != 0)) || (func_801DC054() != 0)) {
                    D_801F1034 = 0xFFU;
                }
                func_801C9AA4();
                D_80186FF0 = -1;
                if (func_801DC054() == 0) {
                    if (func_80186210(0x11) != 0) {
                        stage_result = -2;
                        func_8016C5BC(&g_calendar_date);
                        func_801DB718(3);
                    } else {
                        stage_result = D_80186FF0;
                    }
                } else {
                    stage_result = -2;
                }
                if ((func_80186210(0x11) != 0) && (func_8017223C(0x20) != 0)) {
                    D_80186FF0 = -1;
                    stage_result = 4;
                }
                break;
            case 0x500:
                D_801F0DE0 = 4U;
                stage_result = 5;
                func_801C9AA4();
                exit_code = 5;
                goto request_result;
            }
        }
        goto request_done;
request_result:
        D_80186FF0 = exit_code;
request_done:
        break;
    }
    if (D_801F0DE0 != 0x13) {
        if (D_801F0DE0 != 0xC) {
            {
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
                    func_801FDA70((s32) footer_active, D_801F3658);
                }
            } while (0);
            }
        }
        func_801E1ABC(D_801F3618, D_801F3660);
    }
    if (D_80214F64 != 0) {
        func_80218140();
    }
    hud_check_state = D_801F0DE0;
    hud_show_state = 0;
    switch (hud_check_state) {
    case 2:
        if (func_801B8D10() != 0) {
        case 1:
        case 7:
        case 8:
        case 13:
        case 14:
        case 42:
            hud_show_state = 1;
        }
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
        {
        s32 *field_view = &D_801F3608;
        clock_slide_in = *field_view - 5;
        *field_view = clock_slide_in;
        if (clock_slide_in < 0xEB) {
            *field_view = 0xEB;
        }
        }
    } else {
        {
        s32 *field_view = &D_801F3608;
        clock_slide_out = *field_view + 5;
        *field_view = clock_slide_out;
        if (clock_slide_out >= 0x14B) {
            *field_view = 0x14A;
        }
        }
    }
    selection_check_state = D_801F0DE0;
    switch (selection_check_state) {
    case 2:
        if (func_801B8D10() != 0) {
        case 8:
        case 13:
        case 1:
            if (D_801F3658 != -1) {
                func_801C0500();
            }
        }
        break;
    }
    if (D_801936E0 != 0) {
        func_8022A86C();
    }
    if (stage_result != 0) {
        if (stage_result != 2) {
            func_800EA76C();
        }
        func_801DFF80();
        func_801BF520();
        func_800712C4(D_801F0B90);
        func_800712C4(D_801F36C0);
        func_800712C4(D_801F3614);
        func_80079618(0x0218E9B4U, -0x11);
        func_80079618(0x02093576U, -0x11);
        func_80079618(0x021AF9F8U, -0x11);
        func_8020E9E0();
        func_8017BED4();
        func_801E16F4();
        func_801DD530();
        func_801DE57C();
        func_801707F4();
    }
    if (D_801F0DE0 != 0x30) {
        cooldown_timer = D_801F0D84;
        if (cooldown_timer != 0) {
            D_801F0D84 = (s32) (cooldown_timer - 1);
        }
    }
    return stage_result;
}
