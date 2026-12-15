/*
 * Scripted stage map travel and the actions that run on arrival.
 * Controller state 2 advances the camera focus and a separate world cursor.
 * D_801F0CA4 holds the action. D_801F0E00 and D_801F0E04 carry arguments
 * whose meaning depends on that action, often a unit and its target.
 *
 * For travel speed, adjust the increments in stage_map_begin_camera_action
 * and check the per axis stopping tests in func_0010DDB4. For gameplay
 * changes, follow the request back to stage_map_dispatch_pending_unit_requests.
 * Some modes resolve the same event without a camera move. A pending bit
 * in MapUnit.word_78, a camera action and a controller state are separate
 * values even when their numbers coincide.
 */

#include "game/army_records.h"
#include "game/stage_map_options.h"
#include "game/dialogue_inserts.h"
#include "game/camera_f63_view.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/runtime_unit_source.h"
#include "game/sound_channel.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_commands.h"
#include "game/stage_map_dialog_calls.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

struct RuntimeUnit;
struct DeploymentUnit;

typedef double f64;

/* Existing four-byte word view for the first late read.  The real indexed
 * halfword update must invalidate this value before the later direct read.
 * This adds no field beyond that word and no volatile or storage effect. */
typedef struct Func0010DDB4LateIndexWord { s32 value; } Func0010DDB4LateIndexWord;

/* CamF63 offsets +0x14 and +0x20 hold the eye and focus triples. */
typedef struct Func0010DDB4Transform {
    u8 pad_00[0x14];
    f32 field_14;
    f32 field_18;
    f32 field_1C;
    f32 field_20;
    f32 field_24;
    f32 field_28;
} Func0010DDB4Transform;

/* One pointer-sized view of the existing word, with no adjacent storage.
 * For this compiler it retains the store dependency of the following indexed
 * halfword read while allowing that read to move across the scalar message store.
 * This is a compiler workaround, not a claim about an original aggregate. */
typedef struct {
    void *value;
} Func0010DDB4ExistingPointerWord;

extern s32 D_801F0DE0;
extern s32 D_801F0CA4;
extern float D_801F0DC8[];
extern float D_801F3664[3];
extern float D_801F0AD0;

float D_801F0AD4;
float D_801F0AD8;
float D_801F0ADC;
float D_801F0AE0;
float D_801F0AE4;
float D_801F0AE8;
float D_801F0AEC;
float D_801F0B80;
float D_801F0D8C;
float D_801F3604;

extern float D_801F0AF0;
extern float D_801F0D98;
extern float D_801F0DA0;
extern int D_801F3610;
extern unsigned char D_801F365D;
extern f32 D_801F3668;
extern f32 D_801F366C;

/* Action 0x0F compares a relative heading in turns against these bounds. */
static const f64 unit_distance_bounds[2];

extern s32 D_801F0DE8;
extern s32 D_801F0DEC;
extern s32 D_801F0DF0;
extern s32 D_801F0DFC;
extern s32 D_801F0E00;
extern u16 D_801F0E02;
extern s32 D_801F0E04;
extern u16 D_801F0FE4[];
extern u8 D_801F1024[];
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u8 D_801F3600;
extern s32 D_801F3658;
extern s8 D_801F3674;
extern volatile s8 D_801F3680;
extern u16 D_801F36A2;
extern u16 D_801F36D0;
extern u8 D_8018F53C;
extern u8 D_801951B0[];
extern void *D_801AB850;
extern s32 D_801F3A30;
extern s32 D_801F0BA8;
extern s8 D_801F1039[];
extern f32 D_801F0D9C;
extern f32 D_801F0DA4;
extern u8 D_801969B9[];
extern u8 D_801969BA[];
extern u8 D_80196A38[];
extern u8 D_800E9C16;
extern SoundChannel D_800EB240;
extern u8 overlay_a_icache_text_start[];
extern u8 overlay_a_icache_data_start[];
extern u8 overlay_a_dcache_data_start[];
extern u8 overlay_a_dcache_bss_start[];
extern u8 overlay_a_dma_rom_start[];
extern u8 overlay_a_dma_rom_end[];
extern u8 overlay_a_dma_text_start[];
extern u8 overlay_a_bss_start[];
extern u8 overlay_a_bss_end[];
extern u8 overlay_b_icache_text_start[];
extern u8 overlay_b_icache_data_start[];
extern u8 overlay_b_dcache_data_start[];
extern u8 overlay_b_dcache_bss_start[];
extern u8 overlay_b_dma_rom_start[];
extern u8 overlay_b_dma_rom_end[];
extern u8 overlay_b_dma_text_start[];
extern u8 overlay_b_bss_start[];
extern u8 overlay_b_bss_end[];
extern u8 overlay_188b60_icache_text_start[];
extern u8 overlay_188b60_icache_data_start[];
extern u8 overlay_188b60_dcache_data_start[];
extern u8 overlay_188b60_dcache_bss_start[];
extern u8 overlay_188b60_dma_rom_start[];
extern u8 overlay_188b60_dma_rom_end[];
extern u8 overlay_188b60_dma_text_start[];
extern u8 overlay_188b60_bss_start[];
extern u8 overlay_188b60_bss_end[];
extern u8 overlay_17f9c0_icache_text_start[];
extern u8 overlay_17f9c0_icache_data_start[];
extern u8 overlay_17f9c0_dcache_data_start[];
extern u8 overlay_17f9c0_dcache_bss_start[];
extern u8 overlay_17f9c0_dma_rom_start[];
extern u8 overlay_17f9c0_dma_rom_end[];
extern u8 overlay_17f9c0_dma_text_start[];
extern u8 overlay_17f9c0_bss_start[];
extern u8 overlay_17f9c0_bss_end[];

extern float func_0002CB80(float, float);
extern float __builtin_sqrtf(float);
extern u32 func_00022e60(void);
extern void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
extern void func_0005c090(s32, s32);
extern void func_000f6b10(void *, f32 *, f32 *, f32 *);
extern void func_00109C04(void);
extern void func_00109C3C(struct RuntimeUnit *);
extern f32 map_unit_relative_heading_to_unit(void *, void *);
extern void stage_map_resolve_route_target_after_camera(void);
extern void map_unit_set_squad_deployed_flag(const void *unit);
extern void map_unit_leave_or_disband_legion(struct DeploymentUnit *);
extern void map_unit_trim_legion_to_soldier_capacity(struct DeploymentUnit *);
extern s32 func_0012FBB8(s32, s32);
extern void func_00130E60(u16, u8);
extern void stage_map_clear_all_unit_paths(void);
extern void stage_site_dispatch_with_owner_faction(s32);
extern void stage_map_open_item_panel(int);
extern void func_00147BDC(void *);
extern void func_0015DF10(u32 value);
extern void func_0003fb94(SoundChannel *channel, s32 id);
extern void bzero(void *, int);
extern void os_inval_dcache(void *, s32);
extern void os_inval_icache(void *, s32);

/* Four controller layouts, each indexed by button. */
static u16 s_button_masks[4][16] = {
    {
        0x8000, 0x4000, 0x2000, 0x1000, 0x0800, 0x0400, 0x0200, 0x0100,
        0x0000, 0x0000, 0x0020, 0x0010, 0x0008, 0x0004, 0x0002, 0x0001,
    },
    {
        0x8000, 0x4000, 0x2000, 0x1000, 0x0800, 0x0400, 0x0200, 0x0100,
        0x0000, 0x0000, 0x0020, 0x0010, 0x0008, 0x0004, 0x0002, 0x0001,
    },
    {
        0x8000, 0x4000, 0x2000, 0x1000, 0x0800, 0x0400, 0x0200, 0x0100,
        0x0000, 0x0000, 0x0020, 0x0010, 0x0008, 0x0004, 0x0002, 0x0001,
    },
    {
        0x8000, 0x4000, 0x2000, 0x1000, 0x0800, 0x0400, 0x0200, 0x0100,
        0x0000, 0x0000, 0x0020, 0x0010, 0x0008, 0x0004, 0x0002, 0x0001,
    },
};

void *D_801E7DE4[4] = {
    s_button_masks[0], s_button_masks[1], s_button_masks[2], s_button_masks[3],
};
s32 D_801E7DF4 = 0;
s32 D_801E7DF8 = 10;
u8 D_801E7DFC = 0;
u8 D_801E7DFD = 0;
s32 D_801E7E00 = 0;
u8 D_801E7E04 = 0;
u8 D_801E7E05 = 0;
static u32 s_padding_801E7E08[2] = { 0 };

/* === Scripted camera and cursor travel === */

/*
 * Return the active waypoint action (0x18 or 0x19) during state 2.
 * Return zero for every other state or action. Route drawing uses this
 * test to keep the preview visible during these moves.
 */
s32 stage_map_get_waypoint_camera_action(void) {
    s32 action;
    if (D_801F0DE0 != 2) {
        return 0;
    }
    action = D_801F0CA4;
    return action & -((u32)(action - 24) < 2);
}

#define SQUARE(d) ((d) * (d))
/* The comparison and selected square-root expression are both evaluated in retail. */
#define MAGNITUDE(d) ((d) > 0.0f ? (d) : -(d))
#define FLOOR_STEP(step) do { \
    if ((step) != 0.0f && MAGNITUDE(step) < 0.02197265625f) \
        (step) = (step) > 0.0f ? 0.02f : -0.02f; \
} while (0)

/*
 * Aim the CamF63 view and saved cursor at world (x, y, z), lock normal
 * cursor motion and queue mode for arrival. The two triples start from
 * different positions and use fixed increments computed once here.
 */
void stage_map_begin_camera_action(float x, float y, float z, void *view, int mode)
{
    float point[3];
    float origin_x, origin_y, origin_z;
    float horizontal, saved_distance, view_distance;
    point[0] = x;
    point[1] = y;
    point[2] = z;
    /* Keep the cursor's world position in D_801F3664 for later projection. */
    D_801F3664[0] = D_801F0DC8[0];
    D_801F3664[1] = D_801F0DC8[1];
    D_801F3664[2] = D_801F0DC8[2];
    origin_x = ((CamF63 *)view)->at[0];
    origin_y = ((CamF63 *)view)->at[1];
    origin_z = ((CamF63 *)view)->at[2];
    D_801F3610 = 1;
    /* D_801F0AD0 starts the focus target and D_801F0AE8 the cursor target. */
    D_801F0AD0 = x;
    D_801F0AD4 = y;
    D_801F0AD8 = z;
    D_801F0AE8 = point[0];
    D_801F0AEC = point[1];
    D_801F0AF0 = point[2];
    D_801F0CA4 = mode;

    /* Both distances include Y after the initial XZ calculation. */
    saved_distance = func_0002CB80(point[0] - D_801F3664[0], point[2] - D_801F3664[2]);
    saved_distance = MAGNITUDE(__builtin_sqrtf(SQUARE(saved_distance) + SQUARE(point[1] - D_801F3664[1])));
    horizontal = func_0002CB80(x - origin_x, z - origin_z);
    horizontal = MAGNITUDE(__builtin_sqrtf(SQUARE(horizontal) + SQUARE(y - origin_y)));
    view_distance = horizontal;

    if (view_distance != 0.0f) {
        if (view_distance > 11.25f) {
            /*
             * For long moves scale both vectors by 0.8 divided by the
             * focus distance, even if the cursor has farther to travel.
             */
            D_801F0ADC = (x - origin_x) * 0.8f / view_distance;
            D_801F0AE0 = (y - origin_y) * 0.8f / view_distance;
            D_801F0AE4 = (z - origin_z) * 0.8f / view_distance;
            if (saved_distance == 0.0f) {
                D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
            } else {
                D_801F0D8C = (point[0] - D_801F3664[0]) * 0.8f / view_distance;
                D_801F3604 = (point[1] - D_801F3664[1]) * 0.8f / view_distance;
                D_801F0B80 = (point[2] - D_801F3664[2]) * 0.8f / view_distance;
            }
        } else if (view_distance < (D_801F0DA0 - D_801F0D98) / 1024.0f) {
            /*
             * Below one 1024th of the map width, use zero focus steps
             * and divide the cursor displacement into thirds.
             */
            D_801F0ADC = D_801F0AE0 = D_801F0AE4 = 0.0f;
            if (saved_distance == 0.0f) {
                D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
            } else {
                D_801F0D8C = (point[0] - D_801F3664[0]) / 3.0f;
                D_801F3604 = (point[1] - D_801F3664[1]) / 3.0f;
                D_801F0B80 = (point[2] - D_801F3664[2]) / 3.0f;
            }
        } else {
            /* Other nonzero distances use one fifteenth of each displacement. */
            D_801F0ADC = (x - origin_x) / 15.0f;
            D_801F0AE0 = (y - origin_y) / 15.0f;
            D_801F0AE4 = (z - origin_z) / 15.0f;
            if (saved_distance == 0.0f) {
                D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
            } else {
                D_801F0D8C = (point[0] - D_801F3664[0]) / 15.0f;
                D_801F3604 = (point[1] - D_801F3664[1]) / 15.0f;
                D_801F0B80 = (point[2] - D_801F3664[2]) / 15.0f;
            }
        }
    } else {
        /* A focus already at the target gives the cursor five nominal steps. */
        D_801F0ADC = D_801F0AE0 = D_801F0AE4 = 0.0f;
        if (saved_distance == 0.0f) {
            D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
        } else {
            D_801F0D8C = (point[0] - D_801F3664[0]) / 5.0f;
            D_801F3604 = (point[1] - D_801F3664[1]) / 5.0f;
            D_801F0B80 = (point[2] - D_801F3664[2]) / 5.0f;
        }
    }
    {
        unsigned flags = D_801F365D;
        float step = D_801F0ADC;
        D_801F0DE0 = 2;
        D_801F365D = flags | 1;
        /*
         * Apply this test to all six components. Small nonzero steps
         * become signed 0.02, slightly below the comparison threshold.
         */
        if (step != 0.0f && MAGNITUDE(step) < 0.02197265625f)
            D_801F0ADC = D_801F0ADC > 0.0f ? 0.02f : -0.02f;
    }
    FLOOR_STEP(D_801F0AE0);
    FLOOR_STEP(D_801F0AE4);
    FLOOR_STEP(D_801F0D8C);
    FLOOR_STEP(D_801F3604);
    FLOOR_STEP(D_801F0B80);
}

/* === Arrival and controller dispatch === */

/*
 * Store the decoded site ID at word, load overlay A and return word so
 * action 0x02 can read its low halfword after the load.
 */
/* Both real BSS paths return the word address consumed by the halfword read.
 * Taking this handle directly, without first assigning the caller's pointer,
 * keeps its two return copies through both CSE passes. They coalesce into s0
 * and disappear in the late jump pass, retaining the retail indexed read. */
static __inline__ s32 *prepare_case02_overlay(s32 *word, s32 value)
{
    *(volatile s32 *)word = value;
    os_inval_icache(overlay_a_icache_text_start, overlay_a_icache_data_start - overlay_a_icache_text_start);
    os_inval_dcache(overlay_a_dcache_data_start, overlay_a_dcache_bss_start - overlay_a_dcache_data_start);
    func_0002de50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
        (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
    if (&overlay_a_bss_start[0] == &overlay_a_bss_end[0]) {
        return word;
    }
    bzero(overlay_a_bss_start, overlay_a_bss_end - overlay_a_bss_start);
    return word;
}

#define FIRST_MEMBER_PRIMARY_CLASS(squad_index) \
    (g_player_character_records[g_squad_records[(squad_index)].members[0]].record.primary_class_id)

/*
 * Advance transform and project the saved cursor on every call. Return
 * zero in transit, 1 on ordinary completion or 0x23 for the site event
 * transition. On arrival the action chooses the next menu, dialog or
 * map state and consumes any corresponding unit request.
 */
s32 func_0010DDB4(Func0010DDB4Transform *transform) {
    f32 output_position[3];
    f32 projected_position[2];
    /* Scalar lvalues on some members preserve KMC scheduling across the global loads. */
    MapUnit *current_object;
    s32 state_value;
    s32 state_four;
    s32 case17_selector_or_flags;
    s32 case17_index_or_flags;
    s32 case17_state_or_value;
    register f32 delta_y;
    f32 map_z_min;
    register f32 delta_x;
    register f32 initial_zero;
    f32 unit_distance;
    register f32 delta_z;
    register f32 normalized_x;
    register f32 normalized_z;
    register f32 child_normalized_x;
    f32 normalization_work;
    register f32 child_x_base;
    register f32 child_z_base;
    register f32 object_scale;
    register f32 object_height;
    register f32 *state_x;
    f32 axis_delta;
    register f32 axis_zero;
    register f32 axis_value;
    f32 clamp_work;
    register f32 transformed_x;
    register f32 transformed_z;
    register f32 clamp_target_x;
    register f32 clamp_target_y;
    register f32 clamp_target_z;
    register MapUnit **unit_ptr_cursor;
    register s32 cleanup_mask;
    register u8 *child_loop_end;
    s32 spawn_unit_index;
    s32 case17_unit_index;
    s32 secondary_unit_flags;
    s32 current_unit_flags;
    s32 case1e_unit_flags;
    s32 case02_target_index;
    s32 case11_site_offset;
    register s32 primary_object_flags;
    s32 primary_loaded_header;
    s32 primary_first_masked_header;
    s32 primary_second_masked_header;
    s32 object_header_word;
    register s32 initial_object_flags;
    register s32 initial_object_mask;
    register s32 child_record_index;
    register s32 child_record_byte;
    register s32 child_record_offset;
    register u8 *child_record_list;
    register void *primary_object_arg;
    register void *child_object_arg;
    register s32 child_flag_mask;
    register s32 selected_record_index;
    register MapUnit **selected_record_slot;
    s32 *state_base;
    s32 slot_index;
    register s32 cleanup_unit_index;
    register MapUnit **record_table;
    register s32 dispatch_result;
    register s32 next_map_state;
    s32 settled_axis_count;
    register s32 dialog_state_or_timer;
    register s32 fallback_state_or_timer;
    register s32 unit_submode;
    u16 dialog_message_id;
    register s32 case25_dialog_id;
    u32 dispatch_action;
    register u8 *child_member_cursor;
    register s32 final_record_index;
    s32 case2d_slot_address;
    void *final_record;
    register s32 final_result;
    register s32 flags_or_event_bit;
    s32 case1f_mask_work;
    register s32 index_or_event_byte;
    register s32 case11_index;
    register s32 case11_updated_offset;
    void *case11_result;
    s32 case11_integer_word;
    register s32 case11_record_index;
    register s32 case11_site_index;
    register s32 case11_initial_offset;
    register s32 shared_message_state;
    void *shared_record_call_argument;
    register s32 case13_index;
    register s32 case2e_index;
    register s32 case2e_record_index;
    register s32 case2e_state;
    register u8 case2e_flags;
    register s32 case2e_mode;
    register MapUnit **case1e_units;
    s32 case1e_record_index;
    register s32 member_index_or_flags;
    register s32 member_address;
    register u8 *legion_record;
    register s32 member_slot;
    register s32 member_mask;
    register MapUnit **case1e_members;
    register s32 empty_member;
    register s32 unit_offset_or_flags;
    register s32 case22_index;
    register s32 case22_flags;
    register s32 case22_mask;
    register MapUnit **case22_table;
    register s32 case22_state;
    register s32 case22_object_flags;
    register s32 case22_minus_one;
    register s32 case23_index;
    register s32 case23_mask;
    register s32 case23_loaded_flag_byte;
    register s32 case23_global;
    register s32 case23_flags;
    register s32 case23_minus_one;
    register s32 case25_mask;
    register s32 case25_flags;
    register s32 case32_flags;
    register s32 case32_mask;
    register s32 case27_index;
    register s32 case27_mask;
    register u8 case27_global;
    register s32 case27_flags;
    register s32 squad_search;
    u8 squad_index;
    u8 child_unit_index;
    register s32 event_bit_byte_index;
    register s32 case22_unit_id;
    register u8 set_flag_byte;
    register u8 cleared_flag_byte;
    register u8 active_flag_byte;
    /* Actual address then 0/2 flag, with their disjoint working lifetimes. */
    register u32 case0f_secondary_word;
    s32 message_roll;
    register void *stage_bounds_cursor;
    f32 *projected_target;
    void *case1e_lookup_unit;
    void *leader_unit_arg;

    dispatch_result = 0;
    settled_axis_count = 0;
    /* With no focus motion and an exact cursor match, dispatch immediately. */
    if (D_801F0ADC == 0.0f && D_801F0AE0 == 0.0f && D_801F0AE4 == 0.0f) {
        state_x = &D_801F3664[0];
        if (*state_x == D_801F0AE8 && D_801F3668 == D_801F0AEC && D_801F366C == D_801F0AF0) {
            dispatch_result = 1;
            *state_x = D_801F0AE8;
            D_801F3668 = D_801F0AEC;
            D_801F366C = D_801F0AF0;
        }
    }
    if (dispatch_result == 0) {
        /* Preserve the original motion deltas before advancing the three fields. */
        initial_zero = 0.0f;
        /* Preserve the focus minus eye vector so the eye follows the pan. */
        delta_x = transform->field_20 - transform->field_14;
        delta_y = transform->field_24 - transform->field_18;
        delta_z = transform->field_28 - transform->field_1C;
        transform->field_20 += D_801F0ADC;
        transform->field_24 += D_801F0AE0;
        transform->field_28 += D_801F0AE4;
        if (D_801F0D8C == initial_zero && D_801F3604 == initial_zero && D_801F0B80 == initial_zero) {
            D_801F3664[0] = D_801F0AE8;
            D_801F3668 = D_801F0AEC;
            D_801F366C = D_801F0AF0;
            settled_axis_count += 3;
        } else {
            /*
             * A positive cursor step settles at equality. A negative step
             * must cross the target. Each settled component stops advancing.
             */
            state_x = &D_801F3664[0];
            axis_value = *state_x;
            axis_delta = D_801F0D8C;
            axis_value += axis_delta;
            *state_x = axis_value;
            axis_zero = 0.0f;
            if (axis_delta == axis_zero) {
                settled_axis_count += 1;
                D_801F0D8C = axis_zero;
                *state_x = D_801F0AE8;
            } else if (axis_zero < axis_delta) {
                if (D_801F0AE8 <= axis_value) {
                    settled_axis_count += 1;
                    *state_x = D_801F0AE8;
                    D_801F0D8C = axis_zero;
                }
            } else if (axis_value < D_801F0AE8) {
                settled_axis_count += 1;
                *state_x = D_801F0AE8;
                D_801F0D8C = axis_zero;
            }
            state_x = &D_801F3668;
            axis_value = *state_x;
            axis_delta = D_801F3604;
            axis_value += axis_delta;
            *state_x = axis_value;
            axis_zero = 0.0f;
            if (axis_delta == axis_zero) {
                settled_axis_count += 1;
                D_801F3604 = axis_zero;
                *state_x = D_801F0AEC;
            } else if (axis_zero <= axis_delta) {
                if (D_801F0AEC <= axis_value) {
                    settled_axis_count += 1;
                    *state_x = D_801F0AEC;
                    D_801F3604 = axis_zero;
                }
            } else if (axis_value < D_801F0AEC) {
                settled_axis_count += 1;
                *state_x = D_801F0AEC;
                D_801F3604 = axis_zero;
            }
            state_x = &D_801F366C;
            axis_value = *state_x;
            axis_delta = D_801F0B80;
            axis_value += axis_delta;
            *state_x = axis_value;
            axis_zero = 0.0f;
            if (axis_delta == axis_zero) {
                settled_axis_count += 1;
                D_801F0B80 = axis_zero;
                *state_x = D_801F0AF0;
            } else if (axis_zero <= axis_delta) {
                if (D_801F0AF0 <= axis_value) {
                    settled_axis_count += 1;
                    *state_x = D_801F0AF0;
                    D_801F0B80 = axis_zero;
                }
            } else if (axis_value < D_801F0AF0) {
                settled_axis_count += 1;
                *state_x = D_801F0AF0;
                D_801F0B80 = axis_zero;
            }
        }
        /*
         * Focus axes settle on equality in either direction. Zero steps
         * also snap to the target on this path.
         */
        clamp_work = D_801F0ADC;
        clamp_target_x = 0.0f;
        if (clamp_work == clamp_target_x) {
            settled_axis_count += 1;
            transform->field_20 = D_801F0AD0;
        } else if (((clamp_target_x < clamp_work) &&
                    (clamp_work = transform->field_20, clamp_target_x = D_801F0AD0,
                     clamp_target_x <= clamp_work)) ||
                   ((D_801F0ADC < 0.0f) &&
                    (clamp_work = transform->field_20, clamp_target_x = D_801F0AD0,
                     clamp_work <= clamp_target_x))) {
            transform->field_20 = clamp_target_x;
            settled_axis_count += 1;
        }
        clamp_work = D_801F0AE0;
        clamp_target_y = 0.0f;
        if (clamp_work == clamp_target_y) {
            settled_axis_count += 1;
            transform->field_24 = D_801F0AD4;
        } else if (((clamp_target_y < clamp_work) &&
                    (clamp_work = transform->field_24, clamp_target_y = D_801F0AD4,
                     clamp_target_y <= clamp_work)) ||
                   ((D_801F0AE0 < 0.0f) &&
                    (clamp_work = transform->field_24, clamp_target_y = D_801F0AD4,
                     clamp_work <= clamp_target_y))) {
            transform->field_24 = clamp_target_y;
            settled_axis_count += 1;
        }
        clamp_work = D_801F0AE4;
        clamp_target_z = 0.0f;
        if (clamp_work == clamp_target_z) {
            settled_axis_count += 1;
            transform->field_28 = D_801F0AD8;
        } else if (((clamp_target_z < clamp_work) &&
                    (clamp_work = transform->field_28, clamp_target_z = D_801F0AD8,
                     clamp_target_z <= clamp_work)) ||
                   ((D_801F0AE4 < 0.0f) &&
                    (clamp_work = transform->field_28, clamp_target_z = D_801F0AD8,
                     clamp_work <= clamp_target_z))) {
            transform->field_28 = clamp_target_z;
            settled_axis_count += 1;
        }
        transform->field_14 = transform->field_20 - delta_x;
        transform->field_18 = transform->field_24 - delta_y;
        transform->field_1C = transform->field_28 - delta_z;
        /* Count three cursor axes and three focus axes in this update. */
        if (settled_axis_count == 6) {
            dispatch_result = 1;
        }
    }
    /* Publish screen X and Y at cursor offsets +8 and +0x0C. */
    func_000f6b10(transform, &D_801F3664[0], &projected_position[0], &projected_position[1]);
    projected_target = D_801AB850;
    transformed_x = projected_position[0];
    transformed_z = projected_position[1];
    projected_target[2] = transformed_x;
    projected_target[3] = transformed_z;

    if (dispatch_result != 1) {
        return dispatch_result;
    }

    /* === Arrival actions === */

    dispatch_action = D_801F0CA4;
    D_801F3610 = 0;
    D_801F3600 = 0;
    switch (dispatch_action) {
    /*
     * Actions 0 and 0x2F reopen page 1. The return from route viewing
     * selects choice 2 for a legion or 3 for a solo squad.
     */
    case 0x00:
    case 0x2f:
        func_00109C04();
        selected_record_index = D_801F3658;
        state_four = 4;
        D_801F0DE0 = state_four;
        selected_record_slot = &g_map_unit_ptrs[selected_record_index];
        D_801F0FE1 = map_unit_get_command_menu_mode(*selected_record_slot);
        D_801F0FDF = 1;
        if (D_801F0CA4 == 0) {
            D_801F0FE0 = 0;
        } else {
            unit_submode = g_map_unit_ptrs[D_801F3658]->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER;
            D_801F0FE0 = unit_submode ? 2 : 3;
        }
        set_flag_byte = D_801F365D | 1;
        D_801F365D = set_flag_byte;
        break;
    /* Action 1 opens the unit menu at page and choice zero. */
    case 0x01:
        selected_record_index = D_801F3658;
        state_four = 4;
        D_801F0DE0 = state_four;
        selected_record_slot = &g_map_unit_ptrs[selected_record_index];
        D_801F0FE1 = map_unit_get_command_menu_mode(*selected_record_slot);
        active_flag_byte = D_801F365D;
        D_801F0FDF = 0;
        D_801F0FE0 = 0;
        D_801F0DEC = 0;
        D_801F0DF0 = 0;
        active_flag_byte |= 1;
        D_801F365D = active_flag_byte;
        break;
    /*
     * D_801F3A30 encodes sites as 100 plus the site index. Values
     * below 100 address map units directly.
     */
    case 0x02:
        case02_target_index = D_801F3A30;
        if (case02_target_index >= 0x64) {
            current_object = (MapUnit *)prepare_case02_overlay(&D_801F0BA8, case02_target_index - 0x64);
            stage_site_dispatch_with_owner_faction(*(volatile u16 *)((u8 *)current_object + 2));
            D_801F0DF0 = 0;
            D_801F0DE0 = 0xA;
            active_flag_byte = D_801F365D;
            active_flag_byte |= 1;
            D_801F365D = active_flag_byte;
            break;
        }
        current_object = g_map_unit_ptrs[case02_target_index];
        state_base = &D_801F0DE0;
        D_801F3658 = case02_target_index;
        *state_base = 4;
        D_801F0FE1 = map_unit_get_command_menu_mode(current_object);
        D_801F0FE0 = 0;
        D_801F0FDF = 0;
        D_801F0DEC = 0;
        D_801F0DF0 = 0;
        squad_index = current_object->squad_index;
        /* Squad IDs from 30 up enter the member panels in state 0x14. */
        if (squad_index >= 0x1EU) {
            os_inval_icache(overlay_188b60_icache_text_start, overlay_188b60_icache_data_start - overlay_188b60_icache_text_start);
            os_inval_dcache(overlay_188b60_dcache_data_start, overlay_188b60_dcache_bss_start - overlay_188b60_dcache_data_start);
            func_0002de50((u32)overlay_188b60_dma_rom_start, overlay_188b60_dma_text_start,
                (u32)overlay_188b60_dma_rom_end - (u32)overlay_188b60_dma_rom_start);
            if (&overlay_188b60_bss_start[0] != &overlay_188b60_bss_end[0]) {
                bzero(overlay_188b60_bss_start, overlay_188b60_bss_end - overlay_188b60_bss_start);
            }
            stage_map_clear_all_unit_paths();
            set_flag_byte = D_801F365D;

            state_value = 0x14;
            *state_base = state_value;
            set_flag_byte |= 1;
            D_801F365D = set_flag_byte;
            break;
        }
        slot_index = 0;
        /* Only a nonanchor follower skips the eight timed slots here. */
        if ((current_object->flags & 0xC0) == 0x40) {
            cleared_flag_byte = D_801F365D & 0xFE;
            D_801F365D = cleared_flag_byte;
            break;
        }
        squad_search = squad_index;
        do {
            s8 slot;
            do {
                slot = D_801F1039[slot_index];
            } while (0);
            if (slot == squad_search) {
                break;
            }
            slot_index += 1;
        } while (slot_index < 8);
        if (slot_index == 8) {
            break;
        }
        goto squad_slot_found;
    /* === Deploy at headquarters === */

    case 0x15:
        /*
         * First clear active and run cleanup on nonwakeable units in all
         * 50 slots. D_801F0E00 then selects the primary unit to deploy.
         */
        cleanup_unit_index = 0;
        cleanup_mask = -2;
        unit_ptr_cursor = g_map_unit_ptrs;
        do {
            current_object = *unit_ptr_cursor;
            object_header_word = current_object->flags;
            if (!(object_header_word & MAP_UNIT_FLAG_WAKEABLE)) {
                current_object->flags = object_header_word & cleanup_mask;
                func_00147BDC(current_object);
            }
            cleanup_unit_index += 1;
            unit_ptr_cursor += 1;
        } while (cleanup_unit_index < 0x32);
        func_0015DF10(0x17C);
        /* Qualify the integer read; the later shifted base accesses separate float objects. */
        stage_bounds_cursor = (void *)&D_801F0E00;
        spawn_unit_index = *(volatile s32 *)stage_bounds_cursor;
        current_object = g_map_unit_ptrs[spawn_unit_index];
        initial_object_flags = *(s32 *)&current_object->flags;
        initial_object_mask = 0x80000;
        D_801F3658 = spawn_unit_index;
        initial_object_flags |= initial_object_mask;
        *(s32 *)&current_object->flags = initial_object_flags;
        /* Site -1 asks for the first site carrying the HQ flag 0x10. */
        func_0012EA80(-1, &output_position[0]);
        *(f32 *)&current_object->pos[0] = output_position[0];
        *(f32 *)&current_object->pos[1] = output_position[1];
        *(f32 *)&current_object->pos[2] = output_position[2];
        /*
         * Scale Z and X independently into a 64 by 64 grid. The cell
         * below is trunc(Z) times 64 plus trunc(X) after scaling.
         */
        normalized_z = output_position[2];
        map_z_min = D_801F0D9C;
        normalized_z -= map_z_min;
        object_scale = 64.0f;
        normalized_z *= object_scale;
        normalized_z /= D_801F0DA4 - map_z_min;
        normalization_work = D_801F0D98;
        normalized_x = output_position[0];
        normalized_x -= normalization_work;
        normalized_x *= object_scale;
        normalized_x /= D_801F0DA0 - normalization_work;
        /* Both facing fields start at three quarters of a turn. */
        object_height = 0.75f;

        primary_loaded_header = *(s32 *)&current_object->flags;
        primary_object_arg = current_object;

        /* Distinct results expose the existing mask chain's scheduling priorities.
         * Coalescing these phases early moves the 0.75 load past the header setup;
         * the compiler's later allocation coalesces them into the retail v0. */
        /*
         * Clear the 0x204 route bits, set active and deployed (0x21)
         * and discard any queued points. The squad record is updated too.
         */
        primary_first_masked_header = primary_loaded_header & ~4;
        primary_second_masked_header = primary_first_masked_header & ~0x200;
        primary_object_flags = primary_second_masked_header | 0x21;
        current_object->field_20 = 0;
        *(f32 *)&current_object->angle = object_height;
        *(f32 *)&current_object->target_angle = object_height;
        *(s32 *)&current_object->flags = primary_object_flags;
        *(s32 *)&current_object->map_cell = ((s32) normalized_z << 6) + (s32) normalized_x;
        map_unit_set_squad_deployed_flag(primary_object_arg);
        unit_ptr_cursor = g_map_unit_ptrs;
        if (*(s32 *)&current_object->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
            child_record_index = func_0012E968(current_object);
            record_table = unit_ptr_cursor;
            stage_bounds_cursor = (s8 *)stage_bounds_cursor - 0x64;

            /*
             * An 11 byte legion row holds flags at +1 and squad IDs at +2.
             * Set row bit 4 and place occupied slots 1 through 4 at the HQ.
             */
            child_record_offset = child_record_index * 0xB;
            child_record_byte = D_801969B9[child_record_offset];
            child_record_list = D_801969BA + child_record_offset;
            child_member_cursor = child_record_list + 1;
            child_loop_end = child_record_list + 5;
            child_record_index = child_record_byte | 4;
            D_801969B9[child_record_offset] = child_record_index;
        position_next_follower:
            child_unit_index = *child_member_cursor;
            if (child_unit_index != 0xFF) {
                current_object = record_table[child_unit_index];
                *(f32 *)&current_object->pos[0] = output_position[0];
                *(f32 *)&current_object->pos[1] = output_position[1];
                *(f32 *)&current_object->pos[2] = output_position[2];
                normalization_work = output_position[2];
                child_z_base = *(f32 *)stage_bounds_cursor;
                normalization_work -= child_z_base;
                normalization_work *= object_scale;
                normalization_work /= ((f32 *)stage_bounds_cursor)[2] - child_z_base;
                child_x_base = ((f32 *)stage_bounds_cursor)[-1];
                child_normalized_x = output_position[0];
                child_normalized_x -= child_x_base;
                child_normalized_x *= object_scale;
                child_normalized_x /= ((f32 *)stage_bounds_cursor)[1] - child_x_base;
                object_header_word = *(s32 *)&current_object->flags;

                child_flag_mask = ~4;
                child_object_arg = current_object;

                object_header_word &= child_flag_mask;

                child_flag_mask = ~0x200;
                object_header_word &= child_flag_mask;
                object_header_word |= 0x21;
                current_object->field_20 = 0;
                *(f32 *)&current_object->angle = object_height;
                *(f32 *)&current_object->target_angle = object_height;
                *(s32 *)&current_object->flags = object_header_word;
                *(s32 *)&current_object->map_cell = ((s32) normalization_work << 6) + (s32) child_normalized_x;
                map_unit_set_squad_deployed_flag(child_object_arg);
            }
            child_member_cursor += 1;
            if ((s32) child_member_cursor < (s32) child_loop_end) {
                goto position_next_follower;
            }
        }
        /*
         * Only the last unit processed gets this destination and home cell
         * copy. It can be a follower even though D_801F3658 still selects
         * the primary unit.
         */
        *(s32 *)&current_object->flags |= MAP_UNIT_FLAG_HAS_DEST;
        *(f32 *)&current_object->dest_pos[0] = *(f32 *)&current_object->pos[0];
        *(f32 *)&current_object->dest_pos[1] = *(f32 *)&current_object->pos[1];
        *(f32 *)&current_object->dest_pos[2] = *(f32 *)&current_object->pos[2];
        *(s32 *)&current_object->home_tile = (s32) (*(s32 *)&current_object->map_cell);
        if (!(*(s32 *)&current_object->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
            leader_unit_arg = current_object;
        } else {
            leader_unit_arg = g_map_unit_ptrs[D_801969BA[func_0012E968(current_object) * 0xB]];
        }
        /* Refresh the site for slot zero but derive the menu from current_object. */
        func_00109C3C((struct RuntimeUnit *)leader_unit_arg);
        D_801F0DE0 = 4;

        D_801F0FE1 = map_unit_get_command_menu_mode(current_object);
        D_801F0FE0 = 0;
        D_801F0FDF = 0;
        break;
    /* === Unit requests and stronghold ownership === */

    case 0x0b:
        /* Consume request 0x01. Actions 0x0C and 0x12 share this dialog path. */
        current_object = g_map_unit_ptrs[D_801F0E00];
        D_801F36D0 = 0x74;
        shared_record_call_argument = current_object;
        *(s32 *)&current_object->word_78 &= -2;
        goto show_record_message;
    case 0x2b:
        /*
         * Clear request 0x200000. Branch 14 of stage_map_finish_text_dialog
         * sets up the timed region slot after the text completes.
         */
        current_object = g_map_unit_ptrs[D_801F0E00];
        D_801F0DFC = 0;
        *(s32 *)&current_object->word_78 &= 0xFFDFFFFF;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        D_801F0DE0 = 0x2D;
        D_801F36D0 = 0x16EU;
        D_801F3680 = 0xE;
        D_801F365D = (u8) (D_801F365D | 1);
        stage_map_clear_all_unit_paths();
        func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
            FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
        break;
    case 0x11:
        /*
         * Request 0x40 takes a site for the player. D_801F0E00 selects
         * the claimant and D_801F0E04 selects the site. On the ordinary
         * stage path, func_00109C3C can queue this for a player squad
         * below 30 only when stationary with no points, a living first
         * character without petrification and a nearby eligible site
         * lacking bit 0x02. The request dispatcher checks for opposing
         * units near the target before starting this camera action.
         */
        current_object = g_map_unit_ptrs[D_801F0E00];
        *(s32 *)&current_object->word_78 &= ~0x40;
        D_801F0DFC = 0;
        case11_result = map_unit_get_squad_leader_or_first_member(current_object);
        case11_record_index = D_801F0E04;

        D_8018F500 = case11_result;
        /*
         * The dialog uses the full site row. The flags in g_stage_site_records
         * are 0x1C bytes into that row, with the same 0x24 stride.
         */
        case11_initial_offset = case11_record_index * sizeof(StageSiteRecord);
        /* Byte offsets keep KMC from moving the flag reads ahead of the dialog stores. */
        D_8018F504 = (u8 *)(D_801951B0 + case11_initial_offset);
        case11_integer_word = *(u16 *)((u32)g_stage_site_records + case11_initial_offset);
        /* Only a site previously carrying 0x04 can start with text 0x10. */
        case11_integer_word &= 4;
        /* Each path writes its selected message before the argument-read join. */
        if (case11_integer_word != 0) {
            D_801F36D0 = 0x10;
        } else {
            D_801F36D0 = 0x29;
        }

        case11_record_index = D_801F0E00;
        case11_site_index = D_801F0E04;
        /*
         * func_0012FBB8 scores the claim and updates Chaos Frame. Rate
         * 0xFF or a squad index of 30 or more skips scoring and returns
         * zero. Otherwise A is the integer mean alignment of member IDs
         * 1 through 98, default 50. HP and status do not filter this mean.
         *
         * Take the absolute gap between A and (rate & 0x7F), add 40 for
         * rate bit 0x80 and add the signed random remainder modulo 8.
         * Use the low 16 bits. Starting at scores 0, 6, 16, 31, 51, 81,
         * 111 and 141 the changes are +2, +1, 0, -1, -2, -3, -4 and -5.
         * Clamp Chaos Frame to 0 through 100. Scores from 31 force text
         * 0x29. A site lacking old bit 0x04 already uses that text.
         */
        case11_integer_word = func_0012FBB8(case11_record_index, case11_site_index);
        if (case11_integer_word != 0) {
            case11_integer_word = 0x29;
            D_801F36D0 = case11_integer_word;
        }
        stage_map_clear_all_unit_paths();
        func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
            FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
        case11_record_index = ((Func0010DDB4LateIndexWord *)&D_801F0E04)->value;
        D_801F0DE0 = 0x2D;
        case11_site_offset = case11_record_index * sizeof(StageSiteRecord);
        /*
         * The two messages lead to the same ownership writes. Clear
         * 0x04 here and set 0x02 below. These flags alone cannot separate
         * liberation from capture. The opposing claim path in
         * stage_map_dispatch_pending_unit_requests reverses those bits and
         * calls stage_site_penalize_chaos_frame for a clamped loss of 2
         * unless the rate is 0xFF.
         */
        *(u16 *)((u32)g_stage_site_records + case11_site_offset) &= 0xFFFB;
        case11_index = D_801F0E04;

        case11_updated_offset = case11_index * sizeof(StageSiteRecord);
        case11_index = *(u16 *)((u32)g_stage_site_records + case11_updated_offset);
        /* Reuse the completed record-index lifetime for the real byte-reset
         * value; the two halfword updates still use their existing working local. */
        case11_record_index = -1;

        D_801F3680 = case11_record_index;
        /*
         * ESET also observes ownership. When the first condition has
         * kind 14 and passes, eset_resolve_section2_gate checks bit 0x02
         * at sites 1, 2, 3 and 6 in order. The first match selects the next
         * node from row byte 14, 15, 16 or 17. In func_00105CC0 a result
         * of 0xFF triggers defeat and cleanup. Other nonzero results set
         * the unit's node at +0xBA before calling func_00121DA8.
         *
         * At victory stage_site_calc_bonus_soldiers counts each 0x02 site.
         * Use rate 50 for 0xFF, otherwise the low seven bits. Multiply
         * base by (rate / 100.0f), then by 0.01 and truncate. Replace
         * each zero with one before summing. The sum narrows to a byte.
         * func_001390F0 limits the grant to room below 200 total soldiers
         * and skips the grant on stage 0x36.
         */
        case11_index |= 2;
        *(u16 *)((u32)g_stage_site_records + case11_updated_offset) = case11_index;
        break;
    case 0x0c:
        /* Consume request 0x02 and select base message 0x42. */
        current_object = g_map_unit_ptrs[D_801F0E00];
        D_801F36D0 = 0x42U;
        shared_record_call_argument = current_object;
        *(s32 *)&current_object->word_78 &= -3;
        goto show_record_message;
    case 0x12:
        /* Consume request 0x80 and select base message 0x5B. */
        current_object = g_map_unit_ptrs[D_801F0E00];
        D_801F36D0 = 0x5BU;
        shared_record_call_argument = current_object;
        *(s32 *)&current_object->word_78 &= -0x81;
    show_record_message:
        /* All three cases capture the unit pointer before updating word_78. */
        D_8018F500 = map_unit_get_squad_leader_or_first_member(shared_record_call_argument);
        stage_map_clear_all_unit_paths();
        /*
         * Add the unit text offset modulo 65536. The nested lookup uses
         * the first member in a 0x19 byte squad and a 0x38 byte character.
         */
        func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
            FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
        shared_message_state = 0x2D;

        D_801F0DE0 = shared_message_state;
        shared_message_state = -1;

        D_801F3680 = shared_message_state;
        D_801F0DFC = 0;

        break;
    case 0x13:
        /*
         * Transfer request 0x100 to a dialog and set unit flag 0x400000.
         * The waypoint and facing commands both clear that flag on entry.
         */
        case13_index = D_801F0E00;
        D_801F0DE0 = 9;
        /* KMC schedules this lookup differently with an array subscript. */
        current_object = *(void **)((s32)g_map_unit_ptrs + case13_index * 4);
        D_801F3680 = -1;
        D_801F36D0 = 7;
        D_801F3674 = 2;
        /* Existing two word updates; keep their meanings as raw masks. */
        *(s32 *)&current_object->word_78 &= ~0x100;
        *(s32 *)current_object |= 0x400000;
        D_801F0DFC = 0;
        break;
    /* === Direct selection and route editing === */

    case 0x16:
        os_inval_icache(overlay_a_icache_text_start, overlay_a_icache_data_start - overlay_a_icache_text_start);
        os_inval_dcache(overlay_a_dcache_data_start, overlay_a_dcache_bss_start - overlay_a_dcache_data_start);
        func_0002de50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
            (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
        if (&overlay_a_bss_start[0] != &overlay_a_bss_end[0]) {
            bzero(overlay_a_bss_start, overlay_a_bss_end - overlay_a_bss_start);
        }
        /* Action 0x16 takes the site directly from the low half of argument one. */
        stage_site_dispatch_with_owner_faction(D_801F0E02);
        next_map_state = 0xA;
        D_801F0DE0 = next_map_state;
        set_flag_byte = D_801F365D | 1;
        D_801F365D = set_flag_byte;
        break;
    case 0x17:
        /*
         * Action 0x17 takes a unit index. For squads below 30 it checks
         * the timed slots even for a nonanchor follower.
         */
        case17_unit_index = D_801F0E00;
        current_object = g_map_unit_ptrs[case17_unit_index];
        D_801F3658 = case17_unit_index;
        case17_selector_or_flags = current_object->squad_index;
        case17_index_or_flags = 0;
        if (case17_selector_or_flags >= 0x1EU) {
            os_inval_icache(overlay_188b60_icache_text_start, overlay_188b60_icache_data_start - overlay_188b60_icache_text_start);
            os_inval_dcache(overlay_188b60_dcache_data_start, overlay_188b60_dcache_bss_start - overlay_188b60_dcache_data_start);
            func_0002de50((u32)overlay_188b60_dma_rom_start, overlay_188b60_dma_text_start,
                (u32)overlay_188b60_dma_rom_end - (u32)overlay_188b60_dma_rom_start);
            if (&overlay_188b60_bss_start[0] != &overlay_188b60_bss_end[0]) {
                bzero(overlay_188b60_bss_start, overlay_188b60_bss_end - overlay_188b60_bss_start);
            }
            case17_index_or_flags = D_801F365D;
            state_value = 0x14;
            D_801F0DE0 = state_value;
            case17_index_or_flags |= 1;
            D_801F365D = (u8) case17_index_or_flags;
            break;
        }
    scan_next_timed_slot:
        if (D_801F1039[case17_index_or_flags] == case17_selector_or_flags) {
            goto finish_timed_slot_search;
        }
        case17_index_or_flags += 1;
        if (case17_index_or_flags < 8) {
            goto scan_next_timed_slot;
        }
    finish_timed_slot_search:
        if (case17_index_or_flags != 8) {
    squad_slot_found:
            /* Either selection path can report a timed slot with message 0x76. */
            case17_selector_or_flags = D_801F365D;
            case17_state_or_value = 9;
            D_801F0DE0 = case17_state_or_value;
            case17_state_or_value = -1;
            D_801F3680 = case17_state_or_value;
            case17_state_or_value = 0x76;
            D_801F36D0 = case17_state_or_value;
            case17_state_or_value = 1;
            D_801F3674 = case17_state_or_value;
            case17_selector_or_flags |= 1;
            D_801F365D = (u8) case17_selector_or_flags;

            func_0015DF10(9);
            break;
        }
        case17_state_or_value = 4;
        D_801F0DE0 = case17_state_or_value;

        D_801F0FE1 = map_unit_get_command_menu_mode(current_object);
        D_801F0FE0 = 0;
        D_801F0FDF = 0;
        active_flag_byte = D_801F365D;

        D_801F0DEC = 0;
        D_801F0DF0 = 0;

        active_flag_byte |= 1;
        D_801F365D = active_flag_byte;
        break;
    /* Resolve the route target on 0x18 or resume the editor on 0x19. */
    case 0x18:
        func_0015DF10(2);
        stage_map_resolve_route_target_after_camera();
        break;
    case 0x19:
        next_map_state = 1;
        D_801F0DE0 = next_map_state;
        cleared_flag_byte = D_801F365D & 0xFE;
        D_801F365D = cleared_flag_byte;
        break;
    /* === Battle clashes and table encounters === */

    case 0x0f:
        /*
         * For a normal clash both arguments index units. func_0010A128
         * marks request 0x10 on both after its search area test and a
         * strict distance test below D_801F3A38 / 2 from the player unit.
         * A target already reserved by a qualifying unit is skipped.
         * The dispatcher can defer this action while flag 0x24 is set.
         */
        case0f_secondary_word = (u32)g_map_unit_ptrs[D_801F0E04];
        /*
         * Apply the camp and 0x1000 adjustments to the second unit first.
         * The common arrival path repeats them for the first unit.
         */
        if ((*(s32 *)&((MapUnit *)case0f_secondary_word)->flags) & 0x20000) {
            ((MapUnit *)case0f_secondary_word)->bytes_b8[0] = 0x30;
            ((MapUnit *)case0f_secondary_word)->bytes_b8[1] = 2;
        }
        secondary_unit_flags = (*(s32 *)&((MapUnit *)case0f_secondary_word)->flags);
        if (secondary_unit_flags & 0x1000) {
            *(s32 *)&((MapUnit *)case0f_secondary_word)->flags = (s32) (secondary_unit_flags & ~0x1000);
            *(s32 *)&((MapUnit *)case0f_secondary_word)->floats_ac[0] = 0;
            *(s32 *)&((MapUnit *)case0f_secondary_word)->floats_ac[1] = 0;
            ((MapUnit *)case0f_secondary_word)->bytes_b4[0] = 0;
        }
        *(s32 *)&((MapUnit *)case0f_secondary_word)->word_78 &= ~0x10;
        current_object = g_map_unit_ptrs[D_801F0E00];
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        /*
         * Use message 5 on a positive query, an unavailable first
         * character or petrification. This skips the heading and roll.
         */
        if (func_001319F0(current_object) != 0 || func_0012DA10(current_object) == 0 ||
            func_0012DA9C(current_object) != 0) {
            D_801F36D0 = 5U;
        } else {
            /*
             * Despite its local name, unit_distance is a relative heading
             * wrapped into [0, 1). The interval [0.375, 0.625) selects a
             * message after contact has already been established.
             */
            unit_distance = map_unit_relative_heading_to_unit(current_object, (void *)case0f_secondary_word);
            case0f_secondary_word = 0;
            if ((unit_distance_bounds[0] <= (f64) unit_distance) &&
                ((f64) unit_distance < unit_distance_bounds[1])) {
                case0f_secondary_word = 2;
            }
            /* Each selected arm performs the same one halfword message write.
             * No message value stays live across another predicate or the helper. */
            /*
             * Camp takes priority over heading. Only the last branch uses
             * a signed remainder modulo 100 with a strict cutoff of 21.
             */
            if (*(s32 *)current_object & 0x20000) {
                D_801F36D0 = 0x21D;
            } else if (case0f_secondary_word != 0) {
                D_801F36D0 = 0x236;
            } else {
                message_roll = (s32)func_00022e60();
                message_roll %= 100;
                if (message_roll < 0x15) {
                    D_801F36D0 = 0x204;
                } else {
                    D_801F36D0 = 0x1EB;
                }
            }
            stage_map_clear_all_unit_paths();
            func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
                FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
            D_8018F53C = 1;
        }
        /* Fall through. */
    case 0x2e:
        /*
         * Both actions enter state 0x11. Only action 0x2E has a table
         * entry in place of a second map unit.
         */
        case2e_record_index = D_801F0E00;

        case2e_state = 0x11;

        D_801F0DE0 = case2e_state;

        case2e_flags = D_801F365D;
        case2e_mode = D_801F0CA4;

        /* The byte address preserves the order of the state store. */
        current_object = *(MapUnit **)((s32)g_map_unit_ptrs + case2e_record_index * 4);
        D_801F3680 = -1;
        D_801F365D = (u8) (case2e_flags | 1);
        if (case2e_mode == 0x2E) {
            D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
            /*
             * func_0013C060 supplies 0x100 plus the encounter ID. On its
             * ordinary roll path, the unsigned remainder modulo 72000 must
             * be at most 10, or 50 with flag 0x11. A later tile weight test
             * doubles the weight for equipment 0xF2.
             */
            case2e_index = D_801F0E04;
            case2e_index -= 0x100;

            /* Read the name pointer after storing the selected character. */
            D_8018F504 = (u8 *)*(const u8 **)((u32)g_class_records + case2e_index * sizeof(CharacterClassRecord));
            if (D_800E9C16 == 2 && func_0012DA10(current_object) != 0 && func_0012DA9C(current_object) == 0) {
                D_801F36D0 = 0x1B9U;
                stage_map_clear_all_unit_paths();
                func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
                    FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
            } else {
                D_801F36D0 = 0x32U;
            }
        } else if (func_001319F0(current_object) == 0 && func_0012DA10(current_object) != 0) {
            func_0012DA9C(current_object);
        }
        os_inval_icache(overlay_17f9c0_icache_text_start, overlay_17f9c0_icache_data_start - overlay_17f9c0_icache_text_start);
        os_inval_dcache(overlay_17f9c0_dcache_data_start, overlay_17f9c0_dcache_bss_start - overlay_17f9c0_dcache_data_start);
        func_0002de50((u32)overlay_17f9c0_dma_rom_start, overlay_17f9c0_dma_text_start,
            (u32)overlay_17f9c0_dma_rom_end - (u32)overlay_17f9c0_dma_rom_start);
        if (&overlay_17f9c0_bss_start[0] != &overlay_17f9c0_bss_end[0]) {
            bzero(overlay_17f9c0_bss_start, overlay_17f9c0_bss_end - overlay_17f9c0_bss_start);
        }
        /*
         * Camp sets bytes +0xB8 and +0xB9. Flag 0x1000 clears itself
         * and the fields at +0xAC, +0xB0 and +0xB4 before battle setup.
         */
        if ((*(s32 *)&current_object->flags) & 0x20000) {
            current_object->bytes_b8[0] = 0x30;
            current_object->bytes_b8[1] = 2;
        }
        current_unit_flags = (*(s32 *)&current_object->flags);
        if (current_unit_flags & 0x1000) {
            *(s32 *)&current_object->flags = (s32) (current_unit_flags & ~0x1000);
            *(s32 *)&current_object->floats_ac[0] = 0;
            *(s32 *)&current_object->floats_ac[1] = 0;
            current_object->bytes_b4[0] = 0;
        }
        /*
         * Drop the target link and pending clash. The next state calls
         * stage_map_update_clash_dialog, which passes both arguments to
         * stage_prepare_battle_clash. For an ordinary opponent the builder
         * marks both clash bits on side two.
         * In eset_evaluate_section3_condition, kind 21 consumes 0x80000000.
         * Kind 26 consumes 0x01000000 when func_801DD2B0 succeeds.
         */
        *(s32 *)&current_object->words_7c[0] = -1;
        *(s32 *)&current_object->word_78 &= ~0x10;
        D_801F0DFC = 0;
        break;
    /* === Unit dialogs and automatic camping === */

    case 0x1a:
        /* Requests 0x400 and 0x800 route to different base texts in state 0x2D. */
        current_object = g_map_unit_ptrs[D_801F0E00];
        *(s32 *)&current_object->word_78 &= ~0x400;
        D_801F0DFC = 0;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        D_801F0DE0 = 0x2D;

        D_801F36D0 = 0x8D;
        goto set_default_dialog_timer;
    case 0x1b:
        current_object = g_map_unit_ptrs[D_801F0E00];
        *(s32 *)&current_object->word_78 &= ~0x800;
        D_801F0DFC = 0;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        D_801F0DE0 = 0x2D;

        D_801F36D0 = 0xA6;
        goto set_default_dialog_timer;
    case 0x1e:
        /*
         * Automatic camp entry consumes 0x2000. The fatigue handler can
         * queue it at exactly 100. This action skips the manual checks
         * and sets camp on the solo unit or every occupied legion slot.
         */
        current_object = g_map_unit_ptrs[D_801F0E00];
        *(s32 *)&current_object->word_78 &= ~0x2000;
        D_801F0DFC = 0;
        stage_map_clear_all_unit_paths();
        case1e_unit_flags = (*(s32 *)&current_object->flags);

        case1e_units = g_map_unit_ptrs;

        case1e_lookup_unit = current_object;
        if (!(case1e_unit_flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
            *(s32 *)&current_object->flags = (s32) (case1e_unit_flags | 0x20000);
        } else {
            case1e_record_index = func_0012E968(current_object);
            member_address = case1e_record_index * 0xB;

            member_index_or_flags = (s32)g_legion_records;

            legion_record = (u8 *)(member_address + member_index_or_flags);
            member_slot = 0;
            empty_member = 0xFF;
            case1e_members = case1e_units;
            member_mask = 0x20000;

            /* LegionRecord.squads begins at +2 and uses 0xFF for vacant slots. */
            do {
                /* One real address computation per iteration, including entry and
                 * backedges; do not peel the zero-counter first iteration in source. */
                member_index_or_flags = (s32)(legion_record + member_slot);
                member_index_or_flags = *(u8 *)(member_index_or_flags + 2);
                member_slot += 1;
                if (member_index_or_flags != empty_member) {
                    member_address = (s32)case1e_members[member_index_or_flags];
                    member_index_or_flags = *(s32 *)member_address;
                    member_index_or_flags |= member_mask;
                    *(s32 *)member_address = member_index_or_flags;
                }
            } while (member_slot < 5);
            /*
             * Use slot zero for the legion dialog record. The HP and status
             * tests below still examine the unit that requested camp.
             */
            case1e_lookup_unit = g_map_unit_ptrs[*(u8 *)(legion_record + 2)];
        }
        D_8018F500 = map_unit_get_squad_leader_or_first_member(case1e_lookup_unit);
        if (func_0012DA10(current_object) != 0 && func_0012DA9C(current_object) == 0) {
            if (*(s32 *)&current_object->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                current_object = g_map_unit_ptrs[D_801969BA[func_0012E968(current_object) * 0xB]];
            }
            D_801F0DE0 = 0x2D;
            D_801F3680 = -1;
            D_801F36D0 = 0xBFU;
            stage_map_clear_all_unit_paths();
            func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
                FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
            break;
        }
        D_801F0DE0 = 9;
        dialog_message_id = 0x11;
        goto store_fallback_message;
    case 0x1f:
        /*
         * Automatic exit consumes 0x4000 and clears camp on the requesting
         * unit alone. Manual exit can clear the whole legion.
         */
        unit_offset_or_flags = D_801F0E00;

        /* Actual existing pointer-table byte offset; end the unscaled value
         * lifetime before loading the object, then reuse it for the flag. */
        unit_offset_or_flags <<= 2;
        current_object = *(MapUnit **)((s32)g_map_unit_ptrs + unit_offset_or_flags);

        /* The first index's lifetime ends at the lookup. Reuse that real
         * working value for the flag update before the second index read. */
        unit_offset_or_flags = current_object->word_78;
        case1f_mask_work = ~0x4000;
        unit_offset_or_flags &= case1f_mask_work;
        current_object->word_78 = unit_offset_or_flags;
        unit_offset_or_flags = D_801F0E00;

        D_801F0DFC = 0;

        D_8018F500 = map_unit_get_squad_leader_or_first_member(
            *(MapUnit **)((u32)g_map_unit_ptrs + unit_offset_or_flags * sizeof(MapUnit *)));
        stage_map_clear_all_unit_paths();
        /* Reuse the finished mask lifetime for the existing header clear. */
        case1f_mask_work = ~0x20000;
        current_object->flags &= case1f_mask_work;
        /*
         * As on entry, the first character test changes the dialog only.
         * The camp flag has already changed even on the fallback path.
         */
        if (func_0012DA10(current_object) != 0 && func_0012DA9C(current_object) == 0) {
            D_801F0DE0 = 0x2D;
            D_801F3680 = -1;
            D_801F36D0 = 0xD8U;
            stage_map_clear_all_unit_paths();
            func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
                FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
            break;
        }
        D_801F0DE0 = 9;
        dialog_message_id = 0x12;
        goto store_fallback_message;
    case 0x21:
        /*
         * Select the requester for branch 5. Dialog completion clears
         * its deployment bit 0x20. Only first member HP and ID are tested here.
         */
        current_object = g_map_unit_ptrs[D_801F0E00];
        D_801F0DFC = 0;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        D_801F3658 = (s32) (D_801F0E00);
        dialog_state_or_timer = func_0012DA10(current_object);
        if (dialog_state_or_timer != 0) {
            dialog_state_or_timer = 0x2D;
            D_801F0DE0 = dialog_state_or_timer;
            dialog_state_or_timer = 0x10A;
            D_801F36D0 = dialog_state_or_timer;
            dialog_state_or_timer = 5;
            D_801F3680 = dialog_state_or_timer;
            stage_map_clear_all_unit_paths();
            func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
                FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
            break;
        }
        fallback_state_or_timer = 9;
        D_801F0DE0 = fallback_state_or_timer;
        fallback_state_or_timer = 0x1A;
        D_801F36D0 = fallback_state_or_timer;
        fallback_state_or_timer = 5;
        goto store_fallback_timer;
    case 0x20:
        /* Resume the inventory panel state. */
        D_801F0DE0 = 0x15;

        break;
    /* === Legion changes and site events === */

    case 0x22:
        case22_index = D_801F0E00;

        current_object = g_map_unit_ptrs[case22_index];

        /* The completed mask is 0xFFFF7FFF, consuming request 0x8000. */
        case22_mask = 0xFFFF0000;

        case22_flags = (*(s32 *)&current_object->word_78);
        case22_mask |= 0x7FFF;
        case22_table = g_map_unit_ptrs;
        case22_flags &= case22_mask;
        *(s32 *)&current_object->word_78 = case22_flags;
        case22_state = 0x2D;
        D_801F0DFC = 0;

        D_801F0DE0 = case22_state;
        case22_object_flags = (*(s32 *)&current_object->flags);
        case22_minus_one = -1;

        D_801F3680 = case22_minus_one;

        /*
         * An anchor uses slot zero for the dialog. Read the row before
         * map_unit_leave_or_disband_legion changes membership.
         */
        case22_object_flags &= MAP_UNIT_FLAG_LEGION_ANCHOR;
        if (case22_object_flags != 0) {
            D_801F36D0 = 0xF1;
            D_8018F500 = map_unit_get_squad_leader_or_first_member(case22_table[D_801969BA[func_0012E968(current_object) * 0xB]]);
            case22_unit_id = D_801969BA[func_0012E968(current_object) * 0xB];
        } else {
            D_801F36D0 = 0x155;
            D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
            case22_unit_id = current_object->squad_index;
        }
        stage_map_clear_all_unit_paths();
        func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
            FIRST_MEMBER_PRIMARY_CLASS(case22_unit_id), 0, 0);
        /*
         * An anchor disables the row and clears membership for every
         * occupied slot. A departing follower shifts later IDs left and
         * writes 0xFF to the last slot.
         */
        map_unit_leave_or_disband_legion((struct DeploymentUnit *)current_object);
        break;
    case 0x23:
        /*
         * Clear request 0x20000 and unlock. The special return value
         * makes func_00102FA0 queue request 0x200 in state 0x63 using the
         * saved unit and site arguments.
         */
        case23_index = D_801F0E00;
        case23_mask = 0xFFFDFFFF;

        current_object = g_map_unit_ptrs[case23_index];

        case23_loaded_flag_byte = D_801F365D;
        case23_flags = (*(s32 *)&current_object->word_78);
        case23_minus_one = -1;

        /* Separate the actual loaded byte from the masked working result.
         * Both feed the same original byte store; no additional read. */
        case23_global = case23_loaded_flag_byte & 0xFE;
        D_801F3658 = case23_minus_one;
        D_801F365D = case23_global;

        case23_flags &= case23_mask;
        *(s32 *)&current_object->word_78 = case23_flags;
        D_801F0DFC = 0;
        D_801F0DE0 = 0;

        dispatch_result = 0x23;
        D_801F0DE8 = 0;
        break;
    case 0x25:
        /*
         * Consume 0x40000 after soldier loss. First character petrification
         * selects the message. Both paths run the same capacity adjustment.
         */
        current_object = g_map_unit_ptrs[D_801F0E00];

        case25_mask = 0xFFFB0000;

        case25_flags = (*(s32 *)&current_object->word_78);
        case25_mask |= 0xFFFF;

        case25_flags &= case25_mask;
        *(s32 *)&current_object->word_78 = case25_flags;
        D_801F0DFC = 0;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        D_801F0DE0 = 0x2D;
        D_801F3680 = -1;
        case25_dialog_id = func_0012DA9C(current_object);
        if (case25_dialog_id == 0) {
            case25_dialog_id = 0x123;
        } else {
            case25_dialog_id = 0x187;
        }
        D_801F36D0 = case25_dialog_id;
        stage_map_clear_all_unit_paths();
        func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
            FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
        /*
         * Compare occupied legion slots 1 through 4 with soldier IDs
         * at least 100 in anchor member slots 1 through 4. Remove excess
         * followers from slot 4 backward, skipping vacancies.
         */
        map_unit_trim_legion_to_soldier_capacity((struct DeploymentUnit *)current_object);
        break;
    case 0x26:
        /* Request 0x80000 uses message 0x13C or fallback 0x21. */
        current_object = g_map_unit_ptrs[D_801F0E00];
        *(s32 *)&current_object->word_78 &= 0xFFF7FFFF;
        D_801F0DFC = 0;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        if (func_0012DA10(current_object) != 0 && func_0012DA9C(current_object) == 0) {
            D_801F0DE0 = 0x2D;
            D_801F36D0 = 0x13C;
            goto set_default_dialog_timer;
        }
        D_801F0DE0 = 9;
        dialog_message_id = 0x21;
    store_fallback_message:
        D_801F36D0 = dialog_message_id;
        fallback_state_or_timer = -1;
    store_fallback_timer:
        D_801F3680 = fallback_state_or_timer;
        fallback_state_or_timer = 2;
        D_801F3674 = fallback_state_or_timer;
        break;
    case 0x32:
        /*
         * Clear 0x02000000 in the request word. Only the fallback below
         * sets the same mask in the unit flags at offset zero.
         */
        current_object = g_map_unit_ptrs[D_801F0E00];
        *(s32 *)&current_object->word_78 &= 0xFDFFFFFF;
        D_801F0DFC = 0;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(current_object);
        if (func_0012DA10(current_object) != 0 && func_0012DA9C(current_object) == 0) {
            D_801F0DE0 = 0x2D;
            D_801F36D0 = 0x24F;
    set_default_dialog_timer:
            dialog_state_or_timer = -1;
            D_801F3680 = dialog_state_or_timer;
            /* Shared state 0x2D dialog. Move from (160, 120) to (160, 50). */
            stage_map_clear_all_unit_paths();
            func_000ec838(0, (D_801F36D0 + func_001316D0(current_object)) & 0xFFFF, 0xA0, 0x78, 0xA0, 0x32,
                FIRST_MEMBER_PRIMARY_CLASS(current_object->squad_index), 0, 0);
            break;
        }
        D_801F0DE0 = 9;
        case32_flags = (*(s32 *)&current_object->flags);

        D_801F36D0 = 0x79U;
        D_801F3680 = -1;
        D_801F3674 = 2;
        case32_mask = 0x02000000;
        case32_flags |= case32_mask;
        *(s32 *)&current_object->flags = case32_flags;
        break;
    case 0x27:
        /* Consume 0x100000, return to idle and remove the unit's 0x20 bit. */
        func_0015DF10(0x17C);
        case27_index = D_801F0E00;
        case27_mask = 0xFFEF0000;

        current_object = g_map_unit_ptrs[case27_index];

        case27_mask |= 0xFFFF;
        /* The existing byte read follows pure local mask completion; keep the
         * actual byte working value for its existing in-place AND and store. */
        case27_global = D_801F365D;
        case27_flags = (*(s32 *)&current_object->word_78);

        case27_global &= 0xFE;
        D_801F365D = case27_global;

        case27_flags &= case27_mask;
        *(s32 *)&current_object->word_78 = case27_flags;
        D_801F0DFC = 0;
        D_801F0DE0 = 0;
        func_0010746C(current_object);
        *(s32 *)&current_object->flags &= ~0x20;
        break;
    /* === Mission events and map rewards === */

    case 0x28:
        /* Resume the site overview. */
        D_801F0DE0 = 0x1A;
        break;
    case 0x29:
        /*
         * func_001390F0 requests this move for lost HQ control or timeout.
         * Defeat modes 1 and 2 require bit 0x02 on the first HQ. Mode 2
         * also requires current minutes since midnight below the limit.
         * HQ loss overrides timeout. A failed protagonist check overrides
         * both and enters state 0x1C directly without this move.
         *
         * Defeat precedes victory. Victory mode 1 tests stage_is_boss_defeated.
         * Mode 2 tests D_801F0FDE for zero. func_001094BC fills that count
         * from active nonplayer units with source indices of at least 30.
         * Flag 0x11 or stage 0x3F blocks this victory path. Successful
         * victory enters state 0x1B separately.
         */
        os_inval_icache(overlay_b_icache_text_start, overlay_b_icache_data_start - overlay_b_icache_text_start);
        os_inval_dcache(overlay_b_dcache_data_start, overlay_b_dcache_bss_start - overlay_b_dcache_data_start);
        func_0002de50((u32)overlay_b_dma_rom_start, overlay_b_dma_text_start,
            (u32)overlay_b_dma_rom_end - (u32)overlay_b_dma_rom_start);
        if (&overlay_b_bss_start[0] != &overlay_b_bss_end[0]) {
            bzero(overlay_b_bss_start, overlay_b_bss_end - overlay_b_bss_start);
        }
        set_flag_byte = D_801F365D;
        next_map_state = 0x1C;
        D_801F0DE0 = next_map_state;
        next_map_state = -1;
        D_801F0DE8 = next_map_state;
        set_flag_byte |= 1;
        D_801F365D = set_flag_byte;
        break;
    case 0x2a: {
        register s32 case2a_mode;
        register s32 case2a_expected;
        register SoundChannel *case2a_arg;
        register u8 *case2a_flag_byte;
        register s32 case2a_flags;
        register s32 case2a_call;

        /*
         * The producer checks ESET bits in D_801F0EBA for mask 8 on
         * stage 0x0D and site zero for bit 2 on stage 0x11. Mark the
         * corresponding stage flag before handing off to state 0x1D.
         */
        case2a_mode = D_8018F481;
        case2a_expected = 0xD;

        if (case2a_mode == case2a_expected) {
            func_0005c090(0xE, 1);
        } else {
            func_0005c090(0xF, 1);
        }
        case2a_flag_byte = MAP_OPTIONS;
        case2a_flags = *case2a_flag_byte;
        case2a_arg = &D_800EB240;
        case2a_call = 0x28A;

        D_8018F56C = 1;
        D_8018F56D = 1;
        D_8018F568 = 0;
        D_801F0DE0 = 0x1D;

        case2a_flags |= 6;
        *case2a_flag_byte = case2a_flags;
        func_0003fb94(case2a_arg, case2a_call);
        break;
    }
    case 0x2c:
        /* Timed region arrival and defeat share the hidden, locked cursor setup. */
        set_flag_byte = D_801F365D;
        next_map_state = 0x1F;
        D_801F0DE0 = next_map_state;
        next_map_state = -1;
        D_801F0DE8 = next_map_state;

        set_flag_byte |= 1;
        D_801F365D = set_flag_byte;

        break;
    case 0x2d:
        /*
         * The dispatcher already cleared request 0x400000. Argument two
         * indexes parallel reward codes and event IDs. Both presentation
         * paths below reach the same inventory call.
         */
        final_record_index = D_801F0E00;

        flags_or_event_bit = D_801F365D;

        index_or_event_byte = D_800E9C16;

        /* Keep the complete slot address separate from its scaled index and the
         * loaded object. Its eliminated address retains a death USE and frame home;
         * collapsing the source phases shrinks the retail frame by eight bytes. */
        case2d_slot_address = (s32)g_map_unit_ptrs;
        final_record_index = (u32)final_record_index << 2;
        case2d_slot_address += final_record_index;
        current_object = *(MapUnit **)case2d_slot_address;
        state_base = &D_801F0DE0;
        final_record_index = 0x1E;
        *state_base = final_record_index;
        final_record_index = -1;
        flags_or_event_bit |= 1;
        D_801F0DE8 = final_record_index;
        D_801F365D = (u8) flags_or_event_bit;
        final_record_index = 2;
        D_801F0DFC = 0;
        /*
         * Mode 2 can defer presentation with base text 0x1A0 and a saved
         * code. The other path opens the item panel immediately.
         */
        if (index_or_event_byte == final_record_index && func_0012DA10(current_object) != 0 &&
            func_001319F0(current_object) == 0 && func_0012DA9C(current_object) == 0) {
            D_801F0E00 = current_object->squad_index;
            final_record = map_unit_get_squad_leader_or_first_member(current_object);
            flags_or_event_bit = D_801F0E04;

            index_or_event_byte = D_801F365D;

            ((Func0010DDB4ExistingPointerWord *)&D_8018F500)->value = final_record;

            /* Unsigned inverse-offset subtraction preserves the 32-bit address.
             * Both CSE passes retain MINUS; combine then cancels the negation into
             * base-first PLUS. A direct addition reverses the retail ADDU operands. */
            /* This computes D_801F0FE4[index] relative to D_801F0DE0. */
            flags_or_event_bit = (u32)flags_or_event_bit << 1;
            flags_or_event_bit = 0U - (u32)flags_or_event_bit;
            flags_or_event_bit = (u32)state_base - (u32)flags_or_event_bit;
            flags_or_event_bit = ((u16 *)flags_or_event_bit)[0x102];
            D_801F36D0 = 0x1A0U;

            index_or_event_byte |= 4;
            D_801F365D = (u8) index_or_event_byte;
            D_801F36A2 = (u16) flags_or_event_bit;
        } else {
            stage_map_open_item_panel((unsigned short)(D_801F0FE4[D_801F0E04]));
        }
        /* Bit 0x8000 selects equipment. The remaining 15 bits hold the ID. */
        func_00130E60(D_801F0FE4[D_801F0E04], 0);
        /* Mark event id in byte id / 8 at bit id modulo 8. */
        index_or_event_byte = D_801F1024[D_801F0E04];
        event_bit_byte_index = index_or_event_byte;
        if (index_or_event_byte < 0) {
            event_bit_byte_index = index_or_event_byte + 7;
        }
        event_bit_byte_index >>= 3;
        flags_or_event_bit = event_bit_byte_index * 8;
        flags_or_event_bit = index_or_event_byte - flags_or_event_bit;
        index_or_event_byte = D_80196A38[event_bit_byte_index];
        final_result = 1;
        final_result <<= flags_or_event_bit;
        index_or_event_byte |= final_result;
        D_80196A38[event_bit_byte_index] = (u8) index_or_event_byte;
        break;
    /* === Return to map control === */

    case 0x30:
        /*
         * Action 0x30 clears the selection and request before unlocking.
         * Action 0x31 unlocks in idle without those two resets.
         */
        D_801F0DE0 = 0x2C;
        D_801F3658 = -1;
        D_801F0DE8 = 0;
        D_801F0DFC = 0;
        cleared_flag_byte = D_801F365D & 0xFE;
        D_801F365D = cleared_flag_byte;
        break;
    case 0x31:
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        cleared_flag_byte = D_801F365D & 0xFE;
        D_801F365D = cleared_flag_byte;
        break;
    case 0x33:
        /* Action 0x33 enters state 0x31 and shares the cursor reset with 0x23. */
        D_801F0DE0 = 0x31;
        D_801F0DE8 = 0;
        break;
    default:
        break;
    }
    return dispatch_result;
}

static const f64 unit_distance_bounds[2] = { 0.375, 0.625 };
