#include "common/types.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_position_lookup.h"

typedef union {
    u8 bytes[128];
    u16 halves[64];
    s32 words[32];
} LocalPacket;

u8 class_get_movement_type(s32, s32);
s32 class_get_row_attack_id(s32, s32, s32);
s32 func_0020144C(u8);
u8 func_002014C4(u32);
int func_00201798(s32, s32, s32, s32);
s32 battle_formation_row_to_world_x(s32);
s32 func_0020BFE4(void);
s32 func_0020C24C(void *);
void *battle_roster_lookup_actor(unsigned int index);
u8 battle_formation_row_to_rank(s32);
s32 battle_roster_find_actor_index(void *);
void func_0021D200(s32, s32, void *);
void func_0021D230(s32, s32, void *, s32);
void func_0021D25C(s32, s32, void *, s32, s32);
void func_0021D28C(s32, s32, void *, s32, s32, s32);
void func_0021D2C0(s32, s32, void *, s32, s32, s32, s32);
void func_0021D334(s32, s32, void *, s32, s32, s32, s32, s32, s32);
void func_0021D7CC(void *);
s32 func_002224F4(void);
s32 func_0022257C(void *, s32, s32 *);
void func_0022A7B8(void *, s32, s32, s32, s32, s32);
void func_0022B06C(void *, u8 *);
int battle_compute_alignment_delta(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
void battle_target_to_formation_pos(s32, s32 *, s32 *);
void memset_00023780(void *, s32);
int rand(void);

s32 func_0022D14C(void *arg0, s32 *arg1)
{
    struct {
        LocalPacket packet;
        s32 buffer[6];
        void *excluded[6];
    } prefix;
    struct {
        s32 x0, y0, x1, y1;
        u8 value;
    } coords;
    s32 pair[2];
    s32 ids[12];
    s32 effects[12];
    s32 emitCode;
    s32 emitExtra;

    s32 *out_time_ptr;
    s32 effect_id;
    s32 start_time;
    s32 action_time;
    s32 anim_duration;
    s32 approach_time;
    s32 step_anim_time;
    s32 return_duration;
    s32 mid_x;
    s32 mid_z;
    s32 max_end_time;
    u8 cast_anim_id;
    u32 effect_amount;
    u8 element_id;
    s32 excluded_count;
    u8 has_target_slot;
    s32 retained_count;
    s32 class_change_id;
    s32 *packet_next_words;
    s32 element_arg;
    s32 *packet_words;
    s16 outcome_flags;
    s32 *target_word_ptr;
    s32 *sched_word_ptr;
    s32 *scan_word_ptr;
    s32 min_start_time;
    s32 actor_z;
    s32 actor_sched_time;
    s32 target_slot_id;
    s32 raw_target_slot;
    u32 rand_lo_qtr;
    s32 row_slot;
    s32 recoil_base_time;
    s32 emit_base_time;
    u32 rand_hi_excl;
    s32 row_attack_id;
    u32 rand_hi_dodge;
    u32 rand_hi_hit;
    u32 rand_hi_half;
    u32 rand_mid_excl;
    s32 excl_return_time;
    u32 rand_mid_dodge;
    u32 rand_mid_hit;
    u32 rand_mid_half;
    u32 rand_hi_qtr;
    u32 rand_mid_qtr;
    s32 hit_base_time;
    s32 halved_amount;
    s32 transform_class;
    s32 recoil_damage;
    s32 recoil_heal;
    s32 actor_end_time;
    s32 next_global_time;
    s32 src_x;
    s32 src_z;
    s32 step_dur;
    s32 target_end_time;
    s32 impact_time;
    s32 elapsed_window;
    s32 excl_end_time;
    s32 dst_x;
    s32 dst_z;
    s32 start_x;
    s32 adjusted_out_time;
    s32 clamped_out_time;
    s32 member_sched_time;
    s32 excl_sched_time;
    u8 effect_elem_byte;
    s32 dup_scan_idx;
    s32 dodge_time;
    s32 dup_count;
    s32 out_list_len;
    s32 delta_z;
    s32 class_change_mode;
    s32 finish_idx;
    s32 table_byte_off;
    s32 delta_x;
    s32 target_idx;
    s32 compact_idx;
    s32 mid_dx;
    s32 empty_sched_time;
    s32 final_sched_time;
    s32 apply_secondary;
    s32 target_hit;
    u16 *compact_acc_src;
    u16 *compact_dmg_src;
    u16 shifted_dmg;
    u32 hit_chance;
    u32 half_hp;
    u32 clamped_empty_time;
    u32 clamped_final_time;
    u8 *compact_flag_src;
    u8 *compact_flag_dst;
    u8 base_anim_id;
    u8 action_kind_val;
    u32 alignment_delta;
    u8 anim_flags;
    s32 raw_element;
    void *anim_entry;
    void *excluded_actor;
    void *pos_actor;
    void *target_half_ptr;
    BattleRosterRecord *filter_actor;
    void *finish_actor;
    void *stream_ctx_inc;
    void *stream_ctx_end;
    BattleRosterRecord *target_actor;
    BattleRosterRecord *sched_actor;

    out_time_ptr = arg1;
    anim_duration = 0;
    mid_x = 0;
    mid_z = 0;
    cast_anim_id = 0;
    effect_amount = 0;
    memset_00023780(&prefix.buffer[0], 0x18);
    effect_id = func_0020144C((*(u8 *)((s8 *)(arg0) + (0x7F)))) & 0xFF;
    excluded_count = 0;
    has_target_slot = 0;
    battle_build_action_target_packet((BattleDispatchDescriptor *)&prefix.packet, (*(u8 *)((s8 *)(arg0) + (0x7F))), (BattleRosterRecord *)arg0);
    raw_element = (*(u8 *)((s8 *)((((*(s32 *)((s8 *)(arg0) + (0x7C))) * 0x10) + 0x80190000)) + (-0x557F)));
    element_id = raw_element;
    target_actor = 0;
    return_duration = 0;
    step_anim_time = 0;
    approach_time = 0;
    max_end_time = 0;
    if ((u32)(raw_element - 9) < 6U) {
        switch (element_id) {
        case 11:
            element_id = 3;
            break;
        case 12:
            element_id = 4;
            break;
        case 9:
        case 13:
            element_id = 1;
            break;
        case 10:
        default:
            element_id = 2;
            break;
        }
    } else if (element_id == 8) {
        element_id = (u8)func_00233568(arg0);
    }
    if ((*(s32 *)((s8 *)(arg0) + (0x7C))) == 0x29) {
        retained_count = 0;
        excluded_count = 0;
        target_idx = 0;
        while (target_idx < prefix.packet.words[3]) {
            s32 *filterWordSource = prefix.packet.words + target_idx;
            filter_actor = battle_roster_lookup_actor(*(s32 *)((u8 *)filterWordSource + 0x10));
            if ((battle_actor_has_flag_1(filter_actor) != 0) || (battle_actor_has_flag_3(filter_actor) != 0) || (battle_actor_has_flag_2(filter_actor) != 0) || ((class_get_movement_type((filter_actor->primary_class_id.bytes.low), (filter_actor->secondary_class_id.bytes.low)) & 0xFF) != 1)) {
                u8 *retainedWord = (u8 *)prefix.packet.words + retained_count * 4;
                u8 *retainedHalf = (u8 *)prefix.packet.words + retained_count * 2;
                u8 *filterHalfSource = (u8 *)prefix.packet.words + target_idx * 2;
                *(s32 *)(retainedWord + 0x10) = *(s32 *)((u8 *)filterWordSource + 0x10);
                *(u16 *)(retainedHalf + 0x38) = *(u16 *)(filterHalfSource + 0x38);
                prefix.packet.bytes[retained_count + 86] = prefix.packet.bytes[target_idx + 86];
                retained_count += 1;
            } else {
                {
                    u8 *excludedSlot = (u8 *)prefix.packet.words + excluded_count * 4;
                    *(void **)(excludedSlot + 152) = filter_actor;
                }
                excluded_count += 1;
            }
            target_idx += 1;
        }
        prefix.packet.words[3] = retained_count;
    }
    if (prefix.packet.words[3] == 0) {
        if ((*(s32 *)((s8 *)(arg0) + (0x7C))) != 0x29) {
            empty_sched_time = (((BattleRosterRecord *)arg0)->scheduled_time);
            min_start_time = *out_time_ptr;
            if (empty_sched_time < min_start_time) {
                empty_sched_time = min_start_time;
            }
            {
                void *emptyStateContext = *(void **)0x801CE8C0;
                u32 emptyGlobalBound;
                (((BattleRosterRecord *)arg0)->scheduled_time) = empty_sched_time;
                emptyGlobalBound = *(u32 *)((s8 *)emptyStateContext + 0x828);
                clamped_empty_time = emptyGlobalBound < (u32)empty_sched_time
                    ? (u32)empty_sched_time : emptyGlobalBound;
            }
            (((BattleRosterRecord *)arg0)->scheduled_time) = (s32)clamped_empty_time;
            func_0021D200(0x1C, (s32)clamped_empty_time, arg0);
            (((BattleRosterRecord *)arg0)->actions_used) = (s32)((((BattleRosterRecord *)arg0)->actions_used) + 1);
            *out_time_ptr = (((BattleRosterRecord *)arg0)->scheduled_time);
            return 0;
        }
        goto block_32;
    }
block_32:
    battle_evaluate_combined_attack_amounts((BattleDispatchDescriptor *)&prefix.packet, (BattleRosterRecord *)arg0, (BattleRosterRecord *)0, (BattleRosterRecord *)0);
    if (func_0020BFE4() != 0) {
        if ((u32)((((BattleRosterRecord *)arg0)->action_kind) - 4) < 2U) {
            void *scanBase073C = *(void **)0x801D073C;
            prefix.buffer[0] = 0;
            cast_anim_id = 0;
            anim_duration = 0;
            if (*(u8 *)scanBase073C != 0) {
                table_byte_off = 0;
                do {
                    anim_entry = (void *)((u32)table_byte_off + (u32)scanBase073C);
                    if (((*(u8 *)((s8 *)(anim_entry) + (0))) == (*(s32 *)((s8 *)(arg0) + (0x7C)))) && ((*(u8 *)((s8 *)(anim_entry) + (1))) == (((BattleRosterRecord *)arg0)->secondary_class_id.word))) {
                        anim_flags = (*(u8 *)((s8 *)(anim_entry) + (2)));
                        base_anim_id = anim_flags & 0x3F;
                        cast_anim_id = base_anim_id;
                        if ((anim_flags & 0x80) && (func_0020D6F8(arg0, battle_roster_lookup_actor(prefix.packet.words[4])) == 0)) {
                            cast_anim_id = base_anim_id + 1;
                        }
                        if (((*(u8 *)((s8 *)(((void *)((u32)table_byte_off + (u32)*(void **)0x801D073C))) + (2))) & 0x40) && (func_0020D6F8(arg0, battle_roster_lookup_actor(prefix.packet.words[4])) != 0)) {
                            cast_anim_id += 1;
                        }
                        anim_duration = func_0022257C((void *)((*(s32 *)((s8 *)(arg0) + (0))) + 0x44), cast_anim_id, 0);
                        prefix.buffer[0] = (s32)(*(u8 *)((s8 *)(((void *)((u32)table_byte_off + (u32)*(void **)0x801D073C))) + (3)));
                    }
                    table_byte_off += 4;
                    scanBase073C = *(void **)0x801D073C;
                } while (*((u8 *)((u32)table_byte_off + (u32)scanBase073C)) != 0);
            }
        }
        if ((((BattleRosterRecord *)arg0)->action_kind) == 5) {
            if (func_0020C24C(arg0) == 0) {
                target_actor = battle_roster_lookup_actor(prefix.packet.words[4]);
                dst_x = (*(s32 *)((s8 *)(target_actor) + (0x5C)));
                src_x = (*(s32 *)((s8 *)(arg0) + (0x5C)));
                delta_x = dst_x - src_x;
                if (delta_x <= 0) {
                    delta_x = src_x - dst_x;
                }
                dst_z = (*(s32 *)((s8 *)(target_actor) + (0x64)));
                src_z = (*(s32 *)((s8 *)(arg0) + (0x64)));
                delta_z = dst_z - src_z;
                if (delta_z <= 0) {
                    delta_z = src_z - dst_z;
                }
                mid_x = battle_formation_row_to_world_x(
                    battle_actor_is_side_zero(arg0) != 0 ? 5 : 3);
                start_x = (*(s32 *)((s8 *)(arg0) + (0x5C)));
                mid_dx = mid_x - start_x;
                /* The real divide/store tails merge after reload in GCC 2.7.2.
                 * Their join keeps the predicate loads out of the divide block
                 * and preserves the required quotient reload in both Y arms. */
                if (mid_dx > 0) {
                    mid_z = (s32)(delta_z * mid_dx) / delta_x;
                } else {
                    mid_dx = start_x - mid_x;
                    mid_z = (s32)(delta_z * mid_dx) / delta_x;
                }
                actor_z = (*(s32 *)((s8 *)(arg0) + (0x64)));
                if ((target_actor->formation_column) < (((BattleRosterRecord *)arg0)->formation_column)) {
                    mid_z = actor_z - mid_z;
                } else {
                    mid_z += actor_z;
                }
                approach_time = func_00222190(arg0, (*(s32 *)((s8 *)(arg0) + (0x5C))), (*(s32 *)((s8 *)(arg0) + (0x64))), mid_x, mid_z);
                step_dur = func_0022257C((void *)((*(s32 *)((s8 *)(arg0) + (0))) + 0x44), 6U, 0);
                step_anim_time = step_dur;
                approach_time += step_dur;
            } else {
                goto block_65;
            }
        } else {
block_65:
            if ((((BattleRosterRecord *)arg0)->action_kind) == 3) {
                cast_anim_id = func_00201798((((BattleRosterRecord *)arg0)->primary_class_id.word), (((BattleRosterRecord *)arg0)->secondary_class_id.word), class_get_row_attack_id((((BattleRosterRecord *)arg0)->primary_class_id.bytes.low), (((BattleRosterRecord *)arg0)->secondary_class_id.bytes.low), battle_formation_row_to_rank((((BattleRosterRecord *)arg0)->formation_row)) & 0xFF) & 0xFF, 0);
                anim_duration = func_0022257C((void *)((*(s32 *)((s8 *)(arg0) + (0))) + 0x44), cast_anim_id, &prefix.buffer[0]);
            }
        }
    } else {
        prefix.buffer[0] = 5;
        approach_time = 0;
    }
    actor_sched_time = (((BattleRosterRecord *)arg0)->scheduled_time);
    adjusted_out_time = *out_time_ptr - (prefix.buffer[0] + approach_time);
    clamped_out_time = adjusted_out_time & ((s32)~adjusted_out_time >> 0x1F);
    start_time = clamped_out_time;
    if (clamped_out_time < actor_sched_time) {
        start_time = actor_sched_time;
    }
    target_idx = 0;
    if (target_idx < prefix.packet.words[3]) {
        sched_word_ptr = prefix.packet.words;
        do {
            target_slot_id = (*(s32 *)((s8 *)(sched_word_ptr) + (0x10)));
            if (target_slot_id < 0x14) {
                sched_actor = battle_roster_lookup_actor(target_slot_id);
            } else {
                battle_target_to_formation_pos(target_slot_id, &coords.x0, &coords.y0);
                sched_actor = battle_roster_find_actor_at_position(coords.x0, coords.y0);
            }
            member_sched_time = (sched_actor->scheduled_time);
            if (start_time < member_sched_time) {
                start_time = member_sched_time;
            }
            target_idx += 1;
            sched_word_ptr++;
        } while (target_idx < prefix.packet.words[3]);
    }
    final_sched_time = (((BattleRosterRecord *)arg0)->scheduled_time);
    if (final_sched_time < start_time) {
        final_sched_time = start_time;
    }
    {
        void *stateContext = *(void **)0x801CE8C0;
        u32 globalBound;
        (((BattleRosterRecord *)arg0)->scheduled_time) = final_sched_time;
        globalBound = *(u32 *)((s8 *)stateContext + 0x828);
        clamped_final_time = globalBound < (u32)final_sched_time
            ? (u32)final_sched_time : globalBound;
    }
    (((BattleRosterRecord *)arg0)->scheduled_time) = (s32)clamped_final_time;
    func_0021D200(0x1C, (s32)clamped_final_time, arg0);
    start_time = (((BattleRosterRecord *)arg0)->scheduled_time);
    action_time = start_time;
    (((BattleRosterRecord *)arg0)->actions_used) = (s32)((((BattleRosterRecord *)arg0)->actions_used) + 1);
    if ((((BattleRosterRecord *)arg0)->secondary_class_id.word) == 0xA4) {
        func_0021D230(0x3E, start_time, arg0, 8);
    } else {
        func_0021D230(0x3E, start_time, arg0, element_id);
    }
    if (func_0020BFE4() != 0) {
        s32 normalEmitCode;
        action_kind_val = (((BattleRosterRecord *)arg0)->action_kind);
        if (action_kind_val == 5) {
            /* Keep this local result separate across the real lookup call;
             * folding it into the persistent value changes retail registers. */
            s32 type5SumValue = start_time + approach_time;
            row_slot = battle_formation_row_to_rank((((BattleRosterRecord *)arg0)->formation_row)) & 0xFF;
            action_time = type5SumValue;
            row_attack_id = class_get_row_attack_id((((BattleRosterRecord *)arg0)->primary_class_id.bytes.low), (((BattleRosterRecord *)arg0)->secondary_class_id.bytes.low), row_slot);
            func_0021D28C(4, start_time, arg0, 0xFF, prefix.packet.words[4], (s32)action_kind_val);
            func_0021D25C(5, action_time - step_anim_time, arg0, 0xFF, 6);
            func_0021D2C0(0xB, action_time, arg0, 0xFF, row_attack_id & 0xFF, effect_id, cast_anim_id);
            goto event_b_done;
        }
        normalEmitCode = class_get_row_attack_id((((BattleRosterRecord *)arg0)->primary_class_id.bytes.low), (((BattleRosterRecord *)arg0)->secondary_class_id.bytes.low), battle_formation_row_to_rank((((BattleRosterRecord *)arg0)->formation_row)) & 0xFF) & 0xFF;
        emitExtra = cast_anim_id;
        func_0021D2C0(0xB, start_time, arg0, 0xFF, normalEmitCode, effect_id, emitExtra);
        if ((((BattleRosterRecord *)arg0)->primary_class_id.word) == 0x87) {
            func_0021D2C0(0xB, start_time, (u8 *)arg0 + 0xF8, 0xFF, normalEmitCode, effect_id, emitExtra);
        }
    } else {
        emitCode = class_get_row_attack_id((((BattleRosterRecord *)arg0)->primary_class_id.bytes.low), (((BattleRosterRecord *)arg0)->secondary_class_id.bytes.low), battle_formation_row_to_rank((((BattleRosterRecord *)arg0)->formation_row)) & 0xFF) & 0xFF;
        func_0021D2C0(0xB, start_time, arg0, 0, emitCode, effect_id, 0);
        if ((((BattleRosterRecord *)arg0)->primary_class_id.word) == 0x87) {
            func_0021D2C0(0xB, start_time, (u8 *)arg0 + 0xF8, 0, emitCode, effect_id, 0);
        }
    }
event_b_done:
    stream_ctx_inc = *(void **)0x801CE8C0;
    (*(u8 *)((s8 *)(stream_ctx_inc) + (0x823))) = (u8)((*(u8 *)((s8 *)(stream_ctx_inc) + (0x823))) + 1);
    raw_target_slot = (*(s32 *)((s8 *)(arg0) + (0x68)));
    start_time += 1;
    if (raw_target_slot >= 0x2F) {
        has_target_slot = 1;
    } else if (raw_target_slot >= 0x14) {
        battle_target_to_formation_pos(raw_target_slot, &coords.x1, &coords.y1);
        pos_actor = battle_roster_find_actor_at_position(coords.x1, coords.y1);
        if (battle_roster_lookup_actor(prefix.packet.words[4]) != pos_actor) {
            has_target_slot = 1;
        }
    }
    if (func_0020BFE4() != 0) {
        s32 excludedTimeBase;
        target_idx = 0;
        if (target_idx < excluded_count) {
            excludedTimeBase = start_time + approach_time;
            do {
                rand_hi_dodge = rand();
                rand_mid_dodge = rand();
                {
                    u32 thirdRandom = rand();
                    rand_hi_dodge <<= 0x12;
                    rand_hi_dodge &= 0x0C000000;
                    rand_mid_dodge <<= 0xF;
                    rand_hi_dodge |= rand_mid_dodge;
                    rand_hi_dodge |= thirdRandom;
                }
                dodge_time = excludedTimeBase + prefix.buffer[0] + (rand_hi_dodge % 3);
                excluded_actor = prefix.excluded[target_idx];
                excl_sched_time = (*(s32 *)((s8 *)(excluded_actor) + (0x94)));
                if (dodge_time < excl_sched_time) {
                    dodge_time = excl_sched_time;
                }
                func_0021D230(0x2E, dodge_time, excluded_actor, 0xFFU);
                target_idx += 1;
            } while (target_idx < excluded_count);
        }
    }
    target_idx = 0;
    if (target_idx < prefix.packet.words[3]) {
        packet_words = prefix.packet.words;
        packet_next_words = &prefix.packet.words[5];
        hit_base_time = start_time + approach_time;
        element_arg = (s32)element_id;
        do {
            u32 mainWordOffset = (u32)(target_idx * 4);
            s32 *target_slot_ptr = (s32 *)(mainWordOffset + (u32)packet_words);
            class_change_id = 0;
            target_actor = battle_roster_lookup_actor((*(s32 *)((s8 *)(target_slot_ptr) + (0x10))));
            if (target_actor != 0) {
                if (battle_actor_is_absent_or_has_flag_0(target_actor) != 0) {
                    compact_idx = target_idx;
                    if (target_idx < (prefix.packet.words[3] - 1)) {
                        {
                            u32 fieldBase = (u32)&prefix.packet.halves[49];
                            compact_dmg_src = (u16 *)((u32)(target_idx * 2) + fieldBase);
                        }
                        {
                            u32 fieldBase = (u32)&prefix.packet.bytes[86];
                            compact_flag_dst = (u8 *)((u32)target_idx + fieldBase);
                        }
                        {
                            u32 fieldBase = (u32)&prefix.packet.bytes[87];
                            compact_flag_src = (u8 *)((u32)target_idx + fieldBase);
                        }
                        {
                            u32 fieldBase = (u32)&prefix.packet.halves[29];
                            compact_acc_src = (u16 *)((u32)(target_idx * 2) + fieldBase);
                        }
                        do {
                            s32 *compactionWordDestination = (s32 *)((u32)(compact_idx * 4) + (u32)packet_words);
                            s32 *compactionWordSource = (s32 *)((u32)(compact_idx * 4) + (u32)packet_next_words);
                            compactionWordDestination[4] = *compactionWordSource;
                            (*(u16 *)((u8 *)packet_words + compact_idx * 2 + 0x38)) = (u16)*compact_acc_src;
                            compact_acc_src++;
                            *compact_flag_dst = *compact_flag_src;
                            shifted_dmg = *compact_dmg_src;
                            compact_flag_src += 1;
                            compact_dmg_src++;
                            (*(u16 *)((u8 *)packet_words + compact_idx * 2 + 0x60)) = shifted_dmg;
                            compact_flag_dst += 1;
                            compact_idx += 1;
                        } while (compact_idx < (prefix.packet.words[3] - 1));
                    }
                    target_idx -= 1;
                    prefix.packet.words[3] -= 1;
                } else {
                    u32 mixedRandomWord;
                    s32 helperResult363 = battle_compute_evasion_power(target_actor);
                    target_half_ptr = (void *)((u32)(target_idx * 2) + (u32)packet_words);
                    hit_chance = battle_compute_hit_chance(arg0, target_actor, (*(u16 *)((s8 *)(target_half_ptr) + (0x38))), helperResult363);
                    rand_hi_hit = rand();
                    rand_mid_hit = rand();
                    mixedRandomWord = ((rand_hi_hit << 0x12) & 0x0C000000) | (rand_mid_hit << 0xF) | rand();
                    effect_amount = (u32)(*(s16 *)((s8 *)(target_half_ptr) + (0x60)));
                    target_hit = hit_chance > (mixedRandomWord % 100U);
                    if (prefix.packet.bytes[2] == 4) {
                        half_hp = (u16)target_actor->hp >> 1;
                        effect_amount = half_hp;
                        if (half_hp == 0) {
                            effect_amount = 1;
                        }
                        if ((s32)effect_amount >= 0x2710) {
                            effect_amount = 0x270F;
                        }
                    }
                    if (prefix.packet.bytes[3] == 9) {
                        effect_amount &= 0 - (battle_actor_secondary_class_is_45_to_48(target_actor) == 0);
                    } else if (prefix.packet.bytes[3] == 3) {
                        target_hit = func_0020C3B4(target_actor) == 0;
                    }
                    if (target_hit != 0) {
                        target_hit = func_002379AC(prefix.packet.bytes[1], target_actor);
                    }
                    apply_secondary = 0;
                    coords.value = 0;
                    if (prefix.packet.bytes[4] == 8) {
                        coords.value = prefix.packet.bytes[5];
                        switch (prefix.packet.bytes[7]) {
                        case 4:
                            if (target_hit != 0) {
                                u32 halfMixedRandomWord;
                                rand_hi_half = rand();
                                rand_mid_half = rand();
                                halfMixedRandomWord = ((rand_hi_half << 0x12) & 0x0C000000) | (rand_mid_half << 0xF) | rand();
                                apply_secondary = (s32)hit_chance / 2;
                                if ((halfMixedRandomWord % 100U) < (u32)apply_secondary) {
                                    apply_secondary = 1;
                                } else {
                                    apply_secondary = 0;
                                }
                            }
                            break;
                        case 5:
                            apply_secondary = target_hit;
                            break;
                        case 6:
                            if ((target_hit != 0) && ((s32)effect_amount >= (s32)target_actor->hp)) {
                            case 2:
                                apply_secondary = 1;
                            }
                            break;
                        case 11:
                            if (target_hit != 0) {
                                rand_hi_qtr = rand();
                                rand_mid_qtr = rand();
                                rand_lo_qtr = rand();
                                apply_secondary = (s32)hit_chance / 4;
                                apply_secondary = (u32)((((rand_hi_qtr << 0x12) & 0x0C000000) | (rand_mid_qtr << 0xF) | rand_lo_qtr) % 100) < apply_secondary;
                            }
                            break;
                        }
                        if (apply_secondary != 0) {
                            apply_secondary = func_002379AC(coords.value, target_actor);
                        }
                    }
                    {
                        u8 *publicationByte = &prefix.packet.bytes[116];
                        publicationByte += target_idx;
                        *publicationByte = apply_secondary;
                    }
                    {
                        if (prefix.packet.bytes[1] == 1) {
                            /* Keep the time store in each real hit arm. The pinned
                             * compiler retains their join during scheduling, then
                             * merges the tails; hoisting the store changes the call
                             * delay slot. */
                            if (target_hit != 0) {
                                func_0022A7B8(target_actor, 0, hit_base_time + prefix.buffer[0], effect_amount, element_arg, 0);
                                class_change_mode = -1;
                                effect_elem_byte = (*(u8 *)((s8 *)((((func_002014C4((u8)effect_id) & 0xFF) * 0x10) + 0x80190000)) + (-0x557F))) & 0xFF;
                                if (coords.value == 3) {
                                    class_change_mode = 0;
                                } else {
                                    if (effect_elem_byte == 10) {
                                        class_change_mode = 1;
                                    } else if (effect_elem_byte == 2) {
                                        class_change_mode = 2;
                                    }
                                }
                                if (class_change_mode != -1) {
                                    s32 *scanPacketBase;
                                    /* Late index birth preserves its short lifetime. The real
                                     * packet base is initialized before the empty-scan guard
                                     * so GCC 2.7.2 can fill both branch delay slots. */
                                    dup_scan_idx = target_idx;
                                    scanPacketBase = prefix.packet.words;
                                    dup_count = 0;
                                    if (target_idx < prefix.packet.words[3]) {
                                        s32 currentWord;
                                        target_word_ptr = (s32 *)((u32)(target_idx * 4) + (u32)scanPacketBase);
                                        currentWord = target_word_ptr[4];
                                        scan_word_ptr = target_word_ptr;
                                        do {
                                            dup_scan_idx += 1;
                                            dup_count += currentWord == scan_word_ptr[4];
                                            scan_word_ptr++;
                                        } while (dup_scan_idx < prefix.packet.words[3]);
                                    }
                                    if ((dup_count ^ 1) == 0) {
                                        class_change_id = battle_find_triggered_class_change(target_actor, class_change_mode);
                                    }
                                }
                                if ((class_change_id != 0) && (battle_actor_is_absent_or_has_flag_0(target_actor) == 0) && (battle_actor_has_flag_1(target_actor) == 0)) {
                                    func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xD, (s32)effect_amount >> 8, (s32)((u8)effect_amount), element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), (s32)((u8)class_change_id));
                                    battle_roster_change_actor_secondary_class(target_actor, class_change_id);
                                } else {
                                    if (apply_secondary != 0) {
                                        func_0022B06C(target_actor, &coords.value);
                                    }
                                    func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0, (s32)effect_amount >> 8, ((u8)effect_amount), element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), apply_secondary ? coords.value : 0);
                                }
                                target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            } else {
                                halved_amount = (s32)effect_amount / 2;
                                effect_amount = halved_amount;
                                if (halved_amount <= 0) {
                                    effect_amount = 1;
                                }
                                if ((s32)effect_amount >= 0x2710) {
                                    effect_amount = 0x270F;
                                }
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 1, (s32)effect_amount >> 8, (s32)((u8)effect_amount), element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), 0);
                                func_0022A7B8(target_actor, 0, hit_base_time + prefix.buffer[0], effect_amount, element_arg, 0);
                                target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            }
                            if ((battle_actor_is_absent_or_has_flag_0(target_actor) != 0) && (battle_actor_is_side_zero(arg0) != 0) && (battle_actor_secondary_class_is_one(arg0) == 0)) {
                                alignment_delta = battle_compute_alignment_delta(arg0, target_actor);
                                if (alignment_delta != 0) {
                                    (*(u8 *)((s8 *)(arg0) + (0x34))) = (u8)((*(u8 *)((s8 *)(arg0) + (0x34))) + alignment_delta);
                                    func_0021D230(0x3F, action_time, arg0, alignment_delta);
                                }
                            }
                            goto mode_done;
                        } else if (prefix.packet.bytes[1] == 2) {
                            target_actor->hp = (u16)(target_actor->hp + func_0020D4C8(target_actor, effect_amount));
                            func_0022B06C(target_actor, &coords.value);
                            func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 2, (s32)effect_amount >> 8, ((u8)effect_amount), element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), coords.value);
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            goto mode_done;
                        } else if (prefix.packet.bytes[1] == 8) {
                            if (target_hit != 0) {
                                (*(s32 *)((s8 *)(target_actor) + (0x40))) = (s32)((*(s32 *)((s8 *)(target_actor) + (0x40))) | 8);
                                if (apply_secondary != 0) {
                                    func_0022B06C(target_actor, &coords.value);
                                }
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 3, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), apply_secondary ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target_actor) != 0) || (battle_actor_has_flag_3(target_actor) != 0) || (battle_actor_has_flag_2(target_actor) != 0)) {
                                /* Retain the real buffer copy before reusing the scalar
                                 * for argument nine; this preserves local allocation. */
                                s32 mode8Extra = prefix.buffer[0];
                                s32 mode8Buffer = mode8Extra;
                                mode8Extra = 0xD;
                                func_0021D334(0x1F, hit_base_time + mode8Buffer, target_actor, 0xF, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), mode8Extra);
                            } else {
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), 0);
                            }
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            goto mode_done;
                        } else if (prefix.packet.bytes[1] == 10) {
                            if (target_hit != 0) {
                                (*(s32 *)((s8 *)(target_actor) + (0x40))) = (s32)((*(s32 *)((s8 *)(target_actor) + (0x40))) | 0x10);
                                func_0021D7CC(target_actor);
                                if (apply_secondary != 0) {
                                    func_0022B06C(target_actor, &coords.value);
                                }
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 7, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), apply_secondary ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target_actor) != 0) || (battle_actor_has_flag_3(target_actor) != 0) || (battle_actor_has_flag_2(target_actor) != 0)) {
                                /* Same real buffer/extra phases as the mode8 arm. */
                                s32 mode10Extra = prefix.buffer[0];
                                s32 mode10Buffer = mode10Extra;
                                mode10Extra = 0xD;
                                func_0021D334(0x1F, hit_base_time + mode10Buffer, target_actor, 0xF, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), mode10Extra);
                            } else {
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), 0);
                            }
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            goto mode_done;
                        } else if (prefix.packet.bytes[1] == 4) {
                            if (target_hit != 0) {
                                (*(s32 *)((s8 *)(target_actor) + (0x40))) = (s32)((*(s32 *)((s8 *)(target_actor) + (0x40))) | 4);
                                if (apply_secondary != 0) {
                                    func_0022B06C(target_actor, &coords.value);
                                }
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 4, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), apply_secondary ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target_actor) != 0) || (battle_actor_has_flag_3(target_actor) != 0) || (battle_actor_has_flag_2(target_actor) != 0)) {
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xF, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), 0xD);
                            } else {
                                /* Keep each default call in its real mode arm. Sharing the call
                                 * in C changes later scratch-register choices in GCC 2.7.2. */
                                func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), coords.value);
                            }
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            goto mode_done;
                        } else if (prefix.packet.bytes[1] == 3) {
                            if (target_hit != 0) {
                                transform_class = battle_find_triggered_class_change(target_actor, 0);
                                class_change_id = transform_class;
                                if (transform_class != 0) {
                                    func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xE, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), (s32)((u8)class_change_id));
                                    battle_roster_change_actor_secondary_class(target_actor, class_change_id);
                                } else {
                                    (*(s32 *)((s8 *)(target_actor) + (0x40))) = (s32)((*(s32 *)((s8 *)(target_actor) + (0x40))) | 2);
                                    if (apply_secondary != 0) {
                                        func_0022B06C(target_actor, &coords.value);
                                    }
                                    func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xB, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), apply_secondary ? coords.value : 0);
                                }
                                (*(s32 *)((s8 *)(target_actor) + (0x94))) = (s32)(hit_base_time + prefix.buffer[0]);
                                outcome_flags = func_002224F4();
                                (*(s16 *)((s8 *)(*(void **)0x801CE8BC) + (0x606A))) = outcome_flags;
                                finish_idx = 0;
                                if (outcome_flags & 0xFFFF) {
loop_241:
                                    finish_actor = battle_roster_lookup_actor(finish_idx);
                                    if (battle_actor_is_absent_or_has_flag_0(finish_actor) == 0) {
                                        (*(s32 *)((s8 *)(finish_actor) + (0x6C))) = (s32)(*(s32 *)((s8 *)(finish_actor) + (0x70)));
                                    }
                                    finish_idx += 1;
                                    if (finish_idx < 0x14) {
                                        goto loop_241;
                                    }
                                }
                            } else {
                                if ((battle_actor_has_flag_1(target_actor) != 0) || (battle_actor_has_flag_3(target_actor) != 0) || (battle_actor_has_flag_2(target_actor) != 0)) {
                                    func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xF, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), 0xD);
                                } else {
                                    func_0021D334(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0, element_arg, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), coords.value);
                                }
                                target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                                goto mode_done;
                            }
                            goto mode_done;
                        }
                    }
                    goto mode_done;
mode_done:;
                    target_end_time = (*(s32 *)((s8 *)(target_actor) + (0x94)));
                    if (max_end_time < target_end_time) {
                        max_end_time = target_end_time;
                    }
                }
            }
            target_idx += 1;
        } while (target_idx < prefix.packet.words[3]);
    }

    if (prefix.packet.bytes[4] == 0xB) {
        if (prefix.packet.bytes[5] == 1) {
            recoil_damage = battle_resolve_single_attack_amount(arg0, target_actor, 1, effect_amount, 0);
            effect_amount = recoil_damage;
            recoil_base_time = start_time + approach_time;
            func_0021D334(0x1F, recoil_base_time + prefix.buffer[0], arg0, 0, recoil_damage >> 8, (s32)((u8)effect_amount), (s32)element_id, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), 0);
            func_0022A7B8(arg0, 0, recoil_base_time + prefix.buffer[0], (u32)effect_amount, (s32)element_id, 0);
        } else if (prefix.packet.bytes[5] == 2) {
            recoil_heal = battle_resolve_single_attack_amount(arg0, target_actor, 1, effect_amount, 0);
            effect_amount = recoil_heal;
            func_0021D334(0x1F, start_time + approach_time + prefix.buffer[0], arg0, 2, recoil_heal >> 8, (s32)((u8)effect_amount), (s32)element_id, (s32)(*(u8 *)((s8 *)(*(void **)0x801CE8C0) + (0x823))), 0);
            (*(u16 *)((s8 *)(arg0) + (0x20))) = (u16)((*(u16 *)((s8 *)(arg0) + (0x20))) + func_0020D4C8(arg0, effect_amount));
        }
    }
    pair[0] = battle_roster_find_actor_index(arg0);
    out_list_len = 0;
    start_time -= 1;
    if ((prefix.packet.bytes[8] == 8) || (prefix.packet.bytes[8] == 9)) {
        goto output_copy;
    }
    if ((prefix.packet.bytes[8] & 0xFF) == 0xA) {
        goto output_copy;
    }
    if (has_target_slot == 0) {
        goto output_copy;
    }
    ids[0] = (*(s32 *)((s8 *)(arg0) + (0x68)));
    out_list_len = 1;
    effects[0] = 0;
output_copy:
    for (target_idx = 0; target_idx < prefix.packet.words[3]; target_idx++) {
        ids[out_list_len] = prefix.packet.words[4 + target_idx];
        effects[out_list_len] = prefix.packet.bytes[116 + target_idx];
        out_list_len++;
    }
    effects[out_list_len] = -1;
    ids[out_list_len] = -1;
    pair[1] = -1;
    emit_base_time = start_time + approach_time;
    func_0021D2C0(0x16, emit_base_time + prefix.buffer[0], 0, effect_id, (s32)&pair[0], (s32)&ids[0], (s32)&effects[0]);
    if ((func_0020BFE4() != 0) && ((((BattleRosterRecord *)arg0)->action_kind) == 5) && (func_0020C24C(arg0) == 0)) {
        return_duration = func_00222344(arg0, mid_x, mid_z, (*(s32 *)((s8 *)(arg0) + (0x5C))), (*(s32 *)((s8 *)(arg0) + (0x64))));
        func_0021D28C(0xA, emit_base_time + anim_duration, arg0, 0xFF, 0xB, return_duration);
        return_duration += func_0022257C((void *)((*(s32 *)((s8 *)(arg0) + (0))) + 0x44), 0xCU, 0);
    }
    impact_time = start_time + approach_time + prefix.buffer[0];
    if (max_end_time < impact_time) {
        max_end_time = impact_time;
    }
    (*(s32 *)((s8 *)(arg0) + (0x84))) = (s32)(approach_time + prefix.buffer[0]);
    elapsed_window = ((max_end_time - start_time) - approach_time) - prefix.buffer[0];
    (*(s32 *)((s8 *)(arg0) + (0x88))) =
        anim_duration < elapsed_window ? elapsed_window : anim_duration;
    (*(s32 *)((s8 *)(arg0) + (0x8C))) = return_duration;
    actor_end_time = start_time + approach_time + prefix.buffer[0] + (*(s32 *)((s8 *)(arg0) + (0x88)));
    (((BattleRosterRecord *)arg0)->scheduled_time) = actor_end_time;
    next_global_time = actor_end_time + 0x200;
    *out_time_ptr = next_global_time;
    stream_ctx_end = *(void **)0x801CE8C0;
    (*(u32 *)((s8 *)(stream_ctx_end) + (0x828))) = (u32)next_global_time;
    func_0021D230(0x20, *out_time_ptr, 0, (*(u8 *)((s8 *)(stream_ctx_end) + (0x823))));
    start_time = *out_time_ptr;
    if (func_0020BFE4() != 0) {
        for (target_idx = 0; target_idx < excluded_count; target_idx++) {
            rand_hi_excl = rand();
            rand_mid_excl = rand();
            excl_return_time = *out_time_ptr + ((((rand_hi_excl << 0x12) & 0x0C000000) | (rand_mid_excl << 0xF) | rand()) % 6);
            func_0021D230(0x2F, excl_return_time, prefix.excluded[target_idx], 0xFFU);
            (*(s32 *)((u8 *)prefix.excluded[target_idx] + 0x94)) = excl_return_time + 0xA;
            excl_end_time = (*(s32 *)((u8 *)prefix.excluded[target_idx] + 0x94));
            if (start_time < excl_end_time) {
                start_time = excl_end_time;
            }
        }
    }
    *out_time_ptr = start_time;
    return 1;
}
