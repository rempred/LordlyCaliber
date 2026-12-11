#include "game/battle_clash.h"
#include "game/ovl03_terrain_height.h"
#include "game/sound_channel_table.h"
#include "game/stage_map_events.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_site.h"
#include "game/sound_channel.h"

#include "game/unit_cleanup.h"

typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef struct RuntimeUnit RuntimeUnit;
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_0005c090(s32, s32);
s32 func_0005c110(s32);
extern void func_00121DA8(RuntimeUnit *unit);
void func_00127154(s32, s32, s32);
s32 stage_site_sum_liberated_base(void);
s32 func_00130C2C(void);
extern void func_00130E60(u16, u8);
s32 stage_site_is_hq_liberated(void);
s32 stage_is_protagonist_alive(void);
s32 func_00139D74(void);
void func_800EA6C8(SoundChannel *);
void memset_00023780(void *, s32);
void os_inval_dcache(void *, s32);
void os_inval_icache(void *, s32);
extern u8 overlay_a_rom_start[];
extern u8 overlay_a_rom_end[];
extern u8 overlay_a_text_start[];
extern u8 overlay_a_data_start[];
extern u8 overlay_a_bss_start[];
extern u8 overlay_a_bss_end[];
extern u8 overlay_a_icache_text_start[];
extern u8 overlay_a_icache_data_start[];
extern u8 overlay_a_dcache_data_start[];
extern u8 overlay_a_dcache_bss_start[];
extern u8 overlay_a_dma_rom_start[];
extern u8 overlay_a_dma_rom_end[];
extern u8 overlay_a_dma_text_start[];
extern u8 overlay_b_rom_start[];
extern u8 overlay_b_rom_end[];
extern u8 overlay_b_text_start[];
extern u8 overlay_b_data_start[];
extern u8 overlay_b_bss_start[];
extern u8 overlay_b_bss_end[];
extern u8 overlay_b_icache_text_start[];
extern u8 overlay_b_icache_data_start[];
extern u8 overlay_b_dcache_data_start[];
extern u8 overlay_b_dcache_bss_start[];
extern u8 overlay_b_dma_rom_start[];
extern u8 overlay_b_dma_rom_end[];
extern u8 overlay_b_dma_text_start[];
extern u8 overlay_c_rom_start[];
extern u8 overlay_c_rom_end[];
extern u8 overlay_c_text_start[];
extern u8 overlay_c_data_start[];
extern u8 overlay_c_bss_start[];
extern u8 overlay_c_bss_end[];
extern u8 overlay_c_icache_text_start[];
extern u8 overlay_c_icache_data_start[];
extern u8 overlay_c_dcache_data_start[];
extern u8 overlay_c_dcache_bss_start[];
extern u8 overlay_c_dma_rom_start[];
extern u8 overlay_c_dma_rom_end[];
extern u8 overlay_c_dma_text_start[];
extern void *scenario_state_slot;
extern void *g_map_unit_ptrs[];
extern u8 D_800EB0DC[];
extern u8 D_8018F481;
extern void *volatile D_8018F58C;
extern u32 g_player_goth;
extern f32 D_801F0D80;
extern u8 D_801F0DE0[];
extern s32 D_801F0DE8;
extern u8 D_801F365D;
extern f32 D_801F369C;
extern s32 D_8021C744;


s32 func_001390F0(void) {
    f32 position[3];
    f32 event_position[3];
    register f32 denominator;
    register f32 y_delta;
    register f32 negative_offset;
    register f32 positive_offset;
    register f32 x_delta;
    register f32 x_base;
    register f32 y_base;
    f32 zero_float;
    s32 site_index;
    s32 timer_step;
    s32 site_offset;
    register u32 event_state;
    s32 eligibility;
    register s32 signed_invalid;
    register s8 *slot_unit_ptr;
    register s32 slot_val;
    register u16 *slot_timer_ptr;
    register s32 slot_check;
    u16 stage_reward_id;
    u32 new_money;
    u32 slot_idx;
    u32 *money;
    register BattleSoldierPool *reward_pair;
    register u8 *slot_flag_ptr;
    register s32 bonus_soldiers;
    s32 total_soldiers;
    u8 dispatch_stage;
    u32 event_dispatch_index;
    s32 member_count;
    u8 stage_id;
    u8 defeat_mode;
    u8 victory_mode;
    void *leader_unit;
    void *event_owner;
    register u8 *state_base;
    register u16 invalid_timer;

    if (*(s32 *)0x801F3610 == 0) {
        goto block_2;
    }
    if (*(s32 *)0x801F0DE0 != 0) {
        goto block_64;
    }
block_2:

    if (*(u8 *)0x801F365D & 2) {
        goto block_64;
    }
    stage_id = *(u8 *)0x8018F481;
    if (stage_id != 2) {
        goto block_18;
    }
    if (func_0005c110(0) == 0) {
        goto block_30;
    }
    if (((*(s32 *)g_map_unit_ptrs[30]) & 0x11) != 0x10) {
        goto block_30;
    }
    event_state = (u32)&g_map_unit_ptrs[30];
    leader_unit = *(void **)event_state;
    (*(s8 *)((s8 *)(leader_unit) + (0xBA))) = 1;
    func_00121DA8(leader_unit);
    os_inval_icache(overlay_a_icache_text_start, overlay_a_icache_data_start - overlay_a_icache_text_start);
    os_inval_dcache(overlay_a_dcache_data_start, overlay_a_dcache_bss_start - overlay_a_dcache_data_start);
    func_0002de50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
        (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
    if (overlay_a_bss_start == overlay_a_bss_end) {
        goto block_8;
    }
    memset_00023780(overlay_a_bss_start, overlay_a_bss_end - overlay_a_bss_start);
block_8:
    func_802173B0(0);
    if (!(*(u16 *)0x801952C8 & 2)) {
        return 1;
    }
    member_count = *(u8 *)0x801952C1;
    if (member_count == 0) {
        return 1;
    }
    for (slot_idx = 0; (s32)slot_idx < (s32)*(u8 *)0x801952C1; slot_idx++) {
        u8 *member = (u8 *)*(s32 *)0x801952C4 + slot_idx;
        s32 member_id = *member;
        if (member_id >= 0) {
            func_001072B8(g_map_unit_ptrs[member_id]);
            func_00127154(0x1E, member_id, 0);
        }
    }
    return 1;
block_18:
    if (stage_id != 0xD) {
        goto block_23;
    }
    if (func_0005c110(0x11) != 0) {
        goto block_23;
    }
    if (func_0005c110(0xE) != 0) {
        goto block_30;
    }
    if (!(*(u16 *)0x801F0EBA & 8)) {
        goto block_30;
    }
    x_delta = *(f32 *)0x801F0DA0;
    x_base = *(f32 *)0x801F0D98;
    x_delta -= x_base;
    x_delta *= 217.0f;
    denominator = 256.0f;
    x_delta /= denominator;

    y_base = *(f32 *)0x801F0D9C;
    y_delta = (*(f32 *)0x801F0DA4 - y_base) * 153.0f / denominator;
    x_base += x_delta;
    y_base += y_delta;
    goto block_29;
block_23:
    if (*(u8 *)0x8018F481 != 0x11) {
        goto block_30;
    }
    if (func_0005c110(0x11) != 0) {
        goto block_30;
    }
    if (func_0005c110(0xF) != 0) {
        goto block_30;
    }
    if (!(*(u16 *)0x801951CC & 2)) {
        goto block_30;
    }
    if (*(s32 *)0x801F0DFC != 0) {
        goto block_30;
    }
    x_delta = *(f32 *)0x801F0DA0;
    x_base = *(f32 *)0x801F0D98;
    x_delta -= x_base;
    x_delta *= 145.0f;
    denominator = 256.0f;
    x_delta /= denominator;

    y_base = *(f32 *)0x801F0D9C;
    y_delta = (*(f32 *)0x801F0DA4 - y_base) * 32.0f / denominator;
    x_base += x_delta;
    y_base += y_delta;
block_29:
    position[0] = x_base;
    position[2] = y_base;
    position[1] = func_000F315C(*(u8 *)0x800E7AB9, x_base, y_base);
    func_0010D484(position[0], position[1], position[2], D_8018F58C, 0x2A);
    D_801F365D = (u8)(D_801F365D | 1);
    return 1;
block_30:
    if (*(void **)0x801F3610 != 0) {
        goto block_64;
    }
    state_base = D_801F0DE0;
    if (*(s32 *)state_base != 0) {
        goto block_64;
    }
    if (*(void **)0x801F0DFC != 0) {
        goto block_64;
    }
    slot_idx = 0;
    signed_invalid = -1;
    invalid_timer = 0xFFFF;
    negative_offset = -0.8f;
    positive_offset = 0.8f;
    slot_flag_ptr = state_base + 0x272;
    event_state = (u32)(state_base + 0x262);
    slot_timer_ptr = (u16 *)event_state;
    slot_unit_ptr = (s8 *)(state_base + 0x259);
loop_34:
    slot_val = *slot_unit_ptr;
    if (slot_val == signed_invalid) {
        goto block_63;
    }
    slot_check = *(s32 *)(0x801F0CB0 + (slot_val * 4));
    state_base = *(u8 **)0x801F361C;
    state_base += *(s32 *)((s8 *)slot_check + 0x14);
    slot_val = *state_base;
    slot_check = *slot_flag_ptr;
    if (slot_check != slot_val) {
        goto block_62;
    }
block_37:
    slot_check = *slot_timer_ptr;
    timer_step = (*(u8 *)0x800E9C13 + 1) * 2;
    *slot_timer_ptr = ((s32) slot_check < timer_step)
        ? 0
        : (slot_val = slot_check - timer_step);
block_40:
block_42:
    if (*slot_timer_ptr != 0) {
        goto block_63;
    }
    zero_float = 0.0f;
    D_801F369C = zero_float;
    D_801F0D80 = zero_float;
    *slot_unit_ptr = signed_invalid;
    *slot_timer_ptr = invalid_timer;
    *slot_flag_ptr = 0;
    func_00139DC0(slot_idx, event_position);
    func_0010D484(event_position[0], event_position[1], event_position[2], D_8018F58C, 0x2C);
    event_owner = *(void **)0x801AB850;
    (*(u32 *)((s8 *)event_state + (-0x23E))) = slot_idx;
    (*(s8 *)((s8 *)event_owner + 4)) = 0;

    dispatch_stage = *(u8 *)0x8018F481;
    event_dispatch_index = dispatch_stage - 0x27;
    switch (event_dispatch_index) {
    case 0: goto dispatch_event_27;
    case 8: case 9: case 21: case 22: goto dispatch_event_group;
    case 12: goto dispatch_event_33;
    default: goto block_128;
    }
dispatch_event_27:
    *(s32 *)0x801F0E00 = slot_idx + 1;
    goto block_61;
dispatch_event_group:
    {
    s32 dispatch_word;

    switch (slot_idx) {
    case 0: goto dispatch_index_0;
    case 1: goto dispatch_index_1;
    case 2: goto dispatch_index_2;
    case 3: goto dispatch_index_3;
    case 4: goto dispatch_index_4;
    case 5: goto dispatch_index_5;
    case 6: goto dispatch_index_6;
    default: goto block_128;
    }
dispatch_index_0:
    *(s32 *)0x801F0E00 = 4;
    goto block_61;
dispatch_index_1:
    dispatch_word = 5;
    goto block_53;
dispatch_index_2:
    dispatch_word = 7;
    goto block_55;
dispatch_index_3:
    *(s32 *)0x801F0E00 = 6;
    goto block_61;
dispatch_index_4:
    dispatch_word = 8;
block_53:
    *(s32 *)0x801F0E00 = dispatch_word;
    *(f32 *)0x801F0D80 = negative_offset;
    goto block_128;
dispatch_index_5:
    dispatch_word = 0xA;
block_55:
    *(s32 *)0x801F0E00 = dispatch_word;
    *(f32 *)0x801F0D80 = positive_offset;
    goto block_128;
dispatch_index_6:
    *(s32 *)0x801F0E00 = 9;
    goto block_61;
    }
dispatch_event_33: {
    /* Define the shared result before either test to preserve the retail
     * return-value sets on the two half-unit paths. */
    s32 result;
    *(s32 *)0x801F0E00 = slot_idx + 0xB;
    result = 1;
    if (slot_idx == 0) {
        *(f32 *)0x801F0D80 = -0.5f;
        return result;
    }
    if (slot_idx == result) {
        *(f32 *)0x801F0D80 = 0.5f;
        return result;
    }
}
/* Keep this exit shared until late scheduling; a direct return gives the
 * bounds checks an earlier equivalent return stub instead of the retail one. */
block_61:
    *(f32 *)0x801F0D80 = 0.0f;
    goto block_128;
block_62:
    *slot_unit_ptr = signed_invalid;
    *slot_timer_ptr = invalid_timer;
    *slot_flag_ptr = 0;
block_63:
    slot_flag_ptr += 1;
    slot_timer_ptr += 1;
    slot_idx += 1;
    slot_unit_ptr += 1;
    if ((s32) slot_idx < 8) {
        goto loop_34;
    }
block_64:
    defeat_mode = *(u8 *)0x801F1037;
    event_state = 0;
    if (defeat_mode == 1) {
        goto block_67;
    }
    if (defeat_mode != 2) {
        goto block_75;
    }
    event_state = (0 - (func_00139D74() == 0)) & 3;
block_67:
    if (stage_site_is_hq_liberated() != 0) {
        goto block_69;
    }
    event_state = 2;
    goto block_71;
block_69:
block_71:
    if (stage_is_protagonist_alive() != 0) {
        goto block_73;
    }
    event_state = 1;
    goto block_75;
block_73:
block_75:
    if (event_state == 0) {
        goto block_88;
    }
    if (event_state != 1) {
        goto block_80;
    }
    os_inval_icache(overlay_b_icache_text_start, overlay_b_icache_data_start - overlay_b_icache_text_start);
    os_inval_dcache(overlay_b_dcache_data_start, overlay_b_dcache_bss_start - overlay_b_dcache_data_start);
    func_0002de50((u32)overlay_b_dma_rom_start, overlay_b_dma_text_start,
        (u32)overlay_b_dma_rom_end - (u32)overlay_b_dma_rom_start);
    if (overlay_b_bss_start == overlay_b_bss_end) {
        goto block_79;
    }
    memset_00023780(overlay_b_bss_start, overlay_b_bss_end - overlay_b_bss_start);
block_79:
    *(s32 *)0x801F0DE0 = 0x1C;
    *(s32 *)0x801F0DE8 = -1;
    D_801F365D = (u8)(D_801F365D | 1);
    goto block_87;
block_80:
    if (event_state == 2) {
        goto block_82;
    }
    goto block_84;
block_82:
    func_0012EA80(-1, position);
    goto block_86;
block_84:
    if (event_state != 3) {
        goto block_87;
    }
    func_0012EA80(func_00130C2C(), position);
block_86:
    func_0010D484(position[0], position[1], position[2], D_8018F58C, 0x29);
block_87:
    func_0005c090(0x21, 1);
    D_801F365D = (u8)(D_801F365D & 0xFD);
    return 1;
block_88:
    victory_mode = *(u8 *)0x801F1036;
    if (victory_mode == 1) {
        goto block_91;
    }
    if (victory_mode == 2) {
        goto block_92;
    }
    goto block_96;
block_91:
    event_state = stage_is_boss_defeated();
    goto block_96;
block_92:
    if (*(u8 *)0x801F0FDE != 0) {
        goto block_94;
    }
    event_state = 1;
    goto block_96;
block_94:
block_96:
    if (func_0005c110(0x11) != 0) {
        return 0;
    }
    eligibility = (*(u8 *)0x8018F481 != 0x3F) & (event_state != 0);
    if (eligibility == 0) {
        goto block_return_zero;
    }
    func_0005c090(0x21, 1);
    site_index = func_00130C2C();
    if (site_index == -1) {
        goto block_100;
    }
    site_offset = site_index * 0x24;
    (*(s16 *)((s8 *)((site_offset + 0x80190000)) + (0x51CC))) = (s16) (((*(u16 *)((s8 *)((site_offset + 0x80190000)) + (0x51CC))) & 0xFFFB) | 2);
block_100:
    os_inval_icache(overlay_c_icache_text_start, overlay_c_icache_data_start - overlay_c_icache_text_start);
    os_inval_dcache(overlay_c_dcache_data_start, overlay_c_dcache_bss_start - overlay_c_dcache_data_start);
    func_0002de50((u32)overlay_c_dma_rom_start, overlay_c_dma_text_start,
        (u32)overlay_c_dma_rom_end - (u32)overlay_c_dma_rom_start);
    if (overlay_c_bss_start == overlay_c_bss_end) {
        goto block_102;
    }
    memset_00023780(overlay_c_bss_start, overlay_c_bss_end - overlay_c_bss_start);
block_102:
    stage_reward_id = *(u16 *)0x801936B8;
    *(s8 *)0x8021C74C = 1;
    if (stage_reward_id == 0) {
        goto block_104;
    }
    *(u16 *)0x8021C740 = stage_reward_id;
    goto block_105;
block_104:
    *(u16 *)0x8021C740 = *(u16 *)0x801936BA;
block_105:
    {
        s32 amount;
        s32 threshold_value;
        s32 base_value;
        *(u8 *)0x8021C748 = stage_site_calc_bonus_soldiers();
        amount = stage_site_sum_liberated_base();
        threshold_value = *(u8 *)0x801936A9;
        base_value = *(u16 *)(0x801E7E1A + (*(u8 *)0x8018F481 * 0xC));
        if (threshold_value < 50) {
            D_8021C744 = (((50 - threshold_value) > 0 ? (50 - threshold_value) : (threshold_value - 50)) * amount / 25) + base_value;
        } else {
            D_8021C744 = (((threshold_value - 50) > 0 ? (threshold_value - 50) : (50 - threshold_value)) * amount / 50) + base_value;
        }
    }
    if (*(u8 *)0x8018F481 == 0x36) {
        goto block_119;
    }
    money = &g_player_goth;
    new_money = *money + *(s32 *)0x8021C744;
    *money = new_money;
    if (new_money > 0x98967FU) {
        *money = 0x98967F;
    }
block_116:
block_118:
    func_00130E60(*(u16 *)0x8021C740, 0);
block_119:
    *(u16 *)0x801936B8 = 0;
    slot_unit_ptr = (s8 *)0xC8;
    if (*(u8 *)0x8018F481 == 0x36) {
        goto block_124;
    }
    reward_pair = &g_player_soldier_pool;
    total_soldiers = reward_pair->total_count;
    bonus_soldiers = *(u8 *)0x8021C748;
    /* Keep the byte view in this comparison and the integer view below.
     * Earlier commoning otherwise reuses the comparison subtraction. */
    if (((s32)slot_unit_ptr - (u8)total_soldiers) >= (s32) bonus_soldiers) {
        goto block_122;
    }
    {
        s32 reserve;
        reserve = g_player_soldier_pool.reserve_count;
        reserve += (s32)slot_unit_ptr - total_soldiers;
        reward_pair->total_count = 0xC8;
        g_player_soldier_pool.reserve_count = reserve;
    }
    goto block_124;
block_122:
    reward_pair->total_count = total_soldiers + bonus_soldiers;
    g_player_soldier_pool.reserve_count += bonus_soldiers;
/* Fresh scalar roles retain the flags-read/word-read order found in retail. */
block_124: {
    u8 flags;
    u8 *final_state;
    s32 final_word;
    flags = D_801F365D;
    final_state = D_800EB0DC;
    final_word = *(s32 *)final_state;
    *(s32 *)D_801F0DE0 = 0x1B;
    D_801F0DE8 = -1;
    D_801F365D = (u8)(flags | 1);
    if (final_word != 0xB) {
        func_800EA6B0((SoundChannel *)(final_state - 0x2C), 0xA, 0xA);
    }
    if (D_8018F481 != 0x36) {
        return 1;
    }
    func_800EA6C8((SoundChannel *)(final_state - 0x2C));
}
block_128:
    return 1;
block_return_zero:
    return 0;
}
