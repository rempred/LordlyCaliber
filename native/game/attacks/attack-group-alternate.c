#include "battle-state.h"
#include "game/combat_selector.h"
#include "game/combat_evaluator.h"
#include "game/battle_art_lookup.h"
#include "game/battle_child_sprite.h"
/* Adapted from accepted func_0022C78C.c, SHA256 0ae794da8f115686d520433f5ea7fd035a01b02c6f1cc6cd24061226e6ee1ae3.
 * The original source remains unchanged. */

/* Each retail copy transfers five 16-byte groups: the full 0x50 bytes. */
s32 equipment_get_inflict_flags(s32);
s32 lc_group_animation(s32, s32, s32, s32);
s32 func_0020BFE4(void);
u16 battle_actor_find_weapon(void *);
void *battle_roster_lookup_actor(unsigned int index);
s32 battle_roster_find_actor_index(void *);
void battle_command_insert_actor_only(s32, s32, void *);
void battle_command_insert_1_payload_word(s32, s32, void *, s32);
void battle_command_insert_2_payload_words(s32, s32, void *, s32, s32);
void battle_command_insert_3_payload_words(s32, s32, void *, s32, s32, s32);
void battle_command_insert_4_payload_words(s32, s32, void *, s32, s32, s32, s32);
s32 battle_actor_can_shift_back_row(void *);
void battle_actor_schedule_damage(void *, s32, s32, s32, s32, u8, s32, s32);
int battle_compute_alignment_delta(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
void memset_00023780(s32 *, s32);
s32 rand(void);

int lc_group_primary(void);
int lc_group_impact(int);
s32 lc_group_alternate(BattleRosterRecord *record, s32 *out_time) {
    union {
        ChildPose copy;
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } local;
    s32 local_buffer[6];
    s32 *time_out;
    s32 local_duration;
    s32 local_returnDuration;
    s32 local_start;
    s32 buffer_add;
    u8 local_field57;
    u8 local_field5B;
    s32 local_effect;
    s32 local_hit;
    s32 action_byte, event_time, field57, field5B, tail84, tail88;
    s32 mode0;
    s32 mode1;
    s32 event_selector;
    s32 target_time0;
    s32 early_input_time;
    s32 stream_code1;
    s32 code_byte;
    s32 time0;
    s32 selector0;
    s32 duration0;
    s32 time1;
    s32 source_value;
    u32 sample0;
    s32 time2;
    s32 event_start;
    s32 time3;
    s32 time4;
    s32 time5;
    u32 sample1;
    s32 field_code;
    s32 offset;
    s32 stream_code0;
    s32 target_index;
    s32 increment;
    s32 tail_duration;

    s32 target_time1;
    s32 end_delta;
    s32 secondary_selector;
    s32 bridge_selector;
    s32 aux_value;
    s32 time;
    s32 end_time;
    s32 record_time;
    s32 early_record_time;
    s32 event_delta;
    s32 candidate_end_time, miss_mask;
    s32 adjust;
    u32 check_value;
    u32 loaded, early_loaded, allocation_value;
    register u32 latest_time;
    register u32 early_latest_time;
    ChildView *entry0;
    void *entry1;
    BattleRosterRecord *target;
    time = 0;
    time_out = out_time;
    local_effect = 0;
    local_returnDuration = 0;
    memset_00023780(local_buffer, 0x18);
    target_index = battle_select_front_row_first_target_index(record);
    (*attack_target(record)) = target_index;
    if (target_index < 0) {
        early_record_time = record->scheduled_time;
        early_input_time = *time_out;
        if (early_record_time < early_input_time) {
            early_record_time = early_input_time;
        }
        record->scheduled_time = early_record_time;
        early_loaded = attack_schedule()->minimum_time;
        if (early_loaded < (u32)early_record_time)
            early_latest_time = early_record_time;
        else
            early_latest_time = early_loaded;
        record->scheduled_time = early_latest_time;
        if (lc_group_primary())
            battle_command_insert_actor_only(0x1C, (s32)early_latest_time, record);
        record->actions_used = (record->actions_used + 1);
        *time_out = record->scheduled_time;
        return 0;
    }
    target = battle_roster_lookup_actor(target_index);
    local_field57 = (u8)target->formation_column;
    local_field5B = (u8)target->formation_row;
    source_value = battle_compute_accuracy_power(record);
    check_value = battle_compute_hit_chance(record, target, source_value,
                                            battle_compute_evasion_power(target));
    sample0 = rand();
    sample1 = rand();
    check_value =
        (u32)((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | rand()) % 100) < check_value;
    local.copy = ((ChildView *)record->primary_children[0])->record;
    mode0 = 0;
    if (check_value == 0) {
        if (battle_art_get_class_response_byte(target->primary_class_id.word,
                                               target->secondary_class_id.word) &
            0xFF) {
            mode0 = 2;
        } else {
            mode0 = 1;
        }
    }
    stream_code0 = lc_group_animation(record->primary_class_id.word,
                                      record->secondary_class_id.word, record->action_id, mode0);
    func_001F0E64(&local.record, stream_code0 & 0xFF);
    func_001F197C(record, &local.evaluator, local_buffer);
    if (func_0020BFE4() != 0) {
        entry0 = record->primary_children[1];
        time = battle_actor_compute_target_approach_time(record, target, entry0->pos[0],
                                                         entry0->pos[2]);
    } else {
        local_buffer[0] = 0;
    }
    offset = time + local_buffer[0];
    record_time = *time_out;
    time = record_time - offset;
    if (time < 0)
        time = 0;
    record_time = record->scheduled_time;
    if (time < record_time) {
        time = record_time;
    }
    target_time0 = target->scheduled_time;
    if ((time + offset) < target_time0) {
        time = target_time0 - offset;
    }
    if (record_time < time) {
        record_time = time;
    }
    record->scheduled_time = record_time;
    loaded = attack_schedule()->minimum_time;
    if (loaded < (u32)record_time)
        latest_time = record_time;
    else
        latest_time = loaded;
    record->scheduled_time = latest_time;
    if (lc_group_primary())
        battle_command_insert_actor_only(0x1C, (s32)latest_time, record);
    time = record->scheduled_time;
    record->actions_used = (record->actions_used + 1);
    if (func_0020BFE4() != 0) {
        if (lc_group_primary())
            battle_command_insert_2_payload_words(0x1D, time, record, 1, stream_code0 & 0xFF);
        if (lc_group_primary())
            battle_command_insert_2_payload_words(0x1D, time, record, 2, 7);
        if (lc_group_primary())
            battle_command_insert_3_payload_words(2, time + local_buffer[0], record, 2,
                                                  (*attack_target(record)), 5);
    }
    entry1 = record->primary_children[1];
    local.copy = ((ChildView *)record->primary_children[1])->record;
    mode1 = 0;
    if (check_value == 0) {
        if (battle_art_get_class_response_byte(target->primary_class_id.word,
                                               target->secondary_class_id.word) &
            0xFF) {
            mode1 = 2;
        } else {
            mode1 = 1;
        }
    }
    time2 = time + offset;
    stream_code1 = lc_group_animation(record->primary_class_id.word,
                                      record->secondary_class_id.word, record->action_id, mode1);
    func_001F0E64(&local.record, stream_code1 & 0xFF);
    local_duration = func_001F197C(record, &local.evaluator, local_buffer);
    if (func_0020BFE4() != 0) {
        if (check_value != 0) {
            if (lc_group_primary())
                battle_command_insert_3_payload_words(6, time2, record, 2, stream_code1,
                                                      record->action_id);
        } else {
            if (lc_group_primary())
                battle_command_insert_3_payload_words(7, time2, record, 2, stream_code1,
                                                      record->action_id);
        }
    } else {
        if (check_value != 0) {
            if (lc_group_primary())
                battle_command_insert_3_payload_words(6, time2, record, 0, 0, record->action_id);
        } else {
            if (lc_group_primary())
                battle_command_insert_3_payload_words(7, time2, record, 0, 0, record->action_id);
        }
        local_duration = 0x14;
        local_buffer[0] = 0xF;
    }
    {
        s32 shift = lc_group_impact(time2 + local_buffer[0]);
        time += shift;
        time2 += shift;
    }
    field_code = equipment_get_element(battle_actor_find_weapon(record) & 0xFFFF);
    buffer_add = local_buffer[0];
    end_time = time2;
    end_time += local_duration;
    /* Unsigned negation/subtraction retains the word-sized sum and pinned
     * GCC operand order. Direct sums commute the addu at retail +0x450. */
    buffer_add = (s32)(0U - (u32)buffer_add);
    buffer_add = (s32)((u32)time2 - (u32)buffer_add);
    event_start = buffer_add - 5;
    local_start = time2;
    if (check_value != 0) {
        code_byte = field_code & 0xFF;
        /* Pinned GCC allocation: the equivalent simpler form changes retail
         * register allocation (15 native word differences). */
        allocation_value = (u32)code_byte | (u32)event_start;
        code_byte = allocation_value & (u32)code_byte;
        if (lc_group_primary())
            battle_command_insert_1_payload_word(0x3E, time, record, code_byte);
        if (func_0020BFE4() != 0) {
            battle_command_insert_4_payload_words(0x17, event_start, 0, 0x5D, code_byte,
                                                  battle_roster_find_actor_index(record),
                                                  (*attack_target(record)));
        }
        if (event_start < local_start) {
            local_start = event_start;
        }
        if (func_0020BFE4() != 0) {
            event_delta = 0x19;
        } else {
            event_delta = 5;
        }
        candidate_end_time = event_delta + event_start;
        goto merge_event_end;
    }
    if (battle_art_get_class_response_byte(target->primary_class_id.word,
                                           target->secondary_class_id.word) &
        0xFF) {
        if (battle_actor_is_side_one(target) != 0) {
            event_selector = 0x60;
        } else {
            event_selector = 0x5F;
        }
        if (func_0020BFE4() != 0) {
            battle_command_insert_4_payload_words(
                0x17, event_start, 0, event_selector, field_code & 0xFF,
                battle_roster_find_actor_index(record), (*attack_target(record)));
        }
        if (event_start < local_start) {
            local_start = event_start;
        }
        miss_mask = 0xF;
        if (func_0020BFE4() == 0)
            miss_mask = 0;
        miss_mask |= 5;
        candidate_end_time = event_start + miss_mask;
    merge_event_end:
        if (end_time < candidate_end_time) {
            end_time = candidate_end_time;
        }
    }
    if (check_value != 0) {
        local_hit = battle_actor_roll_luck_advantage(record, target);
        check_value = battle_resolve_single_attack_amount(record, target, 0, 0, 0);
        if (local_hit != 0) {
            if (func_0020BFE4() != 0) {
                battle_command_insert_actor_only(0x33, (time + offset + local_buffer[0]) - 0xA,
                                                 target);
            }
            battle_command_insert_2_payload_words(0x34, time + offset + local_buffer[0], target,
                                                  0xFF, field_code & 0xFF);
            check_value *= 2;
        }
        selector0 = equipment_get_inflict_flags(battle_actor_find_weapon(record) & 0xFFFF);
        if ((field_code & 0xFF) == 2) {
            secondary_selector = 2;
        } else {
            secondary_selector = 0 - ((selector0 & 0xFF) != 8);
        }
        if (secondary_selector != -1) {
            local_effect = battle_find_triggered_class_change(target, secondary_selector);
        }
        aux_value = 0;
        if (local_effect == 0) {
            aux_value = battle_compute_unblocked_weapon_inflict_mask(record, target);
        }
        action_byte = field_code & 0xFF;
        if (local_hit != 0) {
            adjust = battle_actor_can_shift_back_row(target);
        } else {
            adjust = 0;
        }
        time0 = time + offset;
        /* Pinned GCC allocation: the equivalent simpler form changes retail
         * register allocation (42 native word differences). */
        allocation_value = check_value | (u32)end_time;
        check_value = allocation_value & check_value;
        battle_actor_schedule_damage(target, 0, time0 + local_buffer[0], check_value, action_byte,
                                     aux_value & 0xFF, 1, adjust);
        if ((battle_actor_is_absent_or_has_flag_0(target) != 0) &&
            (battle_actor_is_side_zero(record) != 0) &&
            (battle_actor_secondary_class_is_one(record) == 0)) {
            increment = battle_compute_alignment_delta(record, target);
            if (increment != 0) {
                event_time = time0 + local_duration;
                record->alignment = (record->alignment + increment);
                battle_command_insert_1_payload_word(0x3F, event_time, record, increment);
            }
        }
        if ((local_effect != 0) && (battle_actor_is_absent_or_has_flag_0(target) == 0) &&
            (battle_actor_has_flag_1(target) == 0)) {
            battle_schedule_and_apply_secondary_class_change(target, time + offset + local_duration,
                                                             local_effect);
            goto merge_target_end;
        }
    } else {
        selector0 = battle_art_get_class_response_byte(target->primary_class_id.word,
                                                       target->secondary_class_id.word) &
                    0xFF;
        time3 = time + offset + local_buffer[0];
        local.copy = ((ChildView *)target->primary_children[0])->record;
        func_001F0E64(&local.record, ((0 - (selector0 == 0)) & 0x17) | 0x15);
        check_value = func_001F197C(target, &local.evaluator, 0);
        battle_command_insert_1_payload_word(0xE, time3, target, 0xFF);
        time4 = time3 + check_value;
        local.copy = ((ChildView *)target->primary_children[0])->record;
        bridge_selector = 0x18;
        if (selector0 != 0) {
            bridge_selector = 0x16;
        }
        func_001F0E64(&local.record, bridge_selector);
        duration0 = func_001F197C(target, &local.evaluator, 0);
        battle_command_insert_1_payload_word(0xF, time4, target, 0xFF);
        check_value += duration0;
        candidate_end_time = time4 + check_value;
        if (target->scheduled_time < candidate_end_time) {
            target->scheduled_time = candidate_end_time;
        }
    merge_target_end:
        target_time1 = target->scheduled_time;
        if (end_time < target_time1) {
            end_time = target_time1;
        }
    }
    time1 = time + offset;
    /* Pinned GCC allocation: the equivalent simpler form changes retail
     * register allocation (5 native word differences). */
    allocation_value = (u32)time1 | (u32)local_duration;
    time1 = allocation_value & (u32)time1;
    /* Pinned GCC allocation: the equivalent simpler form changes retail
     * register allocation (5 native word differences). */
    allocation_value = (u32)time1 | (u32)local_start;
    time1 = allocation_value & (u32)time1;
    time5 = time1 + local_duration;
    if (func_0020BFE4() != 0) {
        field57 = local_field57;
        field5B = local_field5B;
        local_returnDuration = battle_actor_compute_target_return_time(
            record, target, field57, field5B,
            (s32)((ChildView *)record->primary_children[1])->pos[0],
            (s32)((ChildView *)record->primary_children[1])->pos[2]);
        if (lc_group_primary())
            battle_command_insert_2_payload_words(8, time5, record, 2, 0xB);
    }
    if (lc_group_primary())
        battle_command_insert_2_payload_words(9, time5 + local_returnDuration, record, 2, 0xC);
    attack_timing(record)->duration[0] = offset;
    end_delta = end_time - local_start;
    attack_timing(record)->duration[1] = end_delta;
    tail_duration = (local_duration + local_returnDuration) - end_delta;
    attack_timing(record)->duration[2] = tail_duration;
    if (tail_duration < 0) {
        attack_timing(record)->duration[2] = 0;
    }
    tail84 = attack_timing(record)->duration[0];
    tail88 = attack_timing(record)->duration[1];
    time5 = local_returnDuration;
    record->scheduled_time = (time1 + local_duration + time5);
    *time_out = time + tail84 + tail88;
    return 1;
}
