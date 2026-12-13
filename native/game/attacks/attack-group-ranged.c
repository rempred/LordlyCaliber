#include "battle-state.h"
#include "game/battle_art_lookup.h"
#include "game/battle_child_sprite.h"
/* Adapted from accepted func_0022BFF8.c, SHA256 c180866c5723ff1338ce29de56ab118aa644e1f51f41054f8d4956c1d5aa131d.
 * The original source remains unchanged. */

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
s32 battle_evaluate_playback_length(void *, s32, s32 *);
s32 battle_actor_can_shift_back_row(void *);
void battle_actor_schedule_damage(void *, s32, s32, s32, s32, u8, s32, s32);
int battle_compute_alignment_delta(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
s32 memset_00023780(s32 *, s32);
s32 rand(void);

int lc_group_primary(void);
int lc_group_impact(int);
s32 lc_group_ranged(BattleRosterRecord *record, s32 *out_time) {
    s32 buffer[6];
    s32 *time_out;
    s32 first_time;
    s32 end_time;
    s32 duration;
    u16 selector_id;
    s32 secondary_result;
    s32 tail_end, tail_pre, tail_first, tail_duration, tail_last, result;
    ChildPose *bridge_data;
    s32 action_byte;
    u32 loaded;
    u32 early_loaded;
    s32 event_selector;
    s32 early_input_time;
    s32 target_time3;
    s32 source_value;
    u32 sample0;
    s32 source_code0;
    s32 source_code1;
    s32 source_code2;
    u32 sample1;
    s32 value;
    s32 stream_code;
    s32 target58_0;
    s32 target_index;
    s32 increment;
    s32 target58_1;
    s32 record_time1;
    s32 record58_0;
    s32 target_time2;
    s32 record58_1;
    s32 record_time0;
    s32 target_time0;
    s32 secondary_selector;
    s32 bridge_selector;
    s32 offset;
    s32 distance;
    s32 time;
    s32 field_code;
    s32 aux_value;
    s32 record_time2;
    s32 code_byte;
    s32 early_record_time;
    s32 adjust;
    u32 check_value;
    register u32 latest_time;
    register u32 early_latest_time;
    BattleRosterRecord *target;
    aux_value = 0;
    time_out = out_time;
    secondary_result = 0;
    memset_00023780(buffer, 0x18);
    target_index = battle_select_kind_1_target_index(record);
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
    stream_code = lc_group_animation(record->primary_class_id.word, record->secondary_class_id.word,
                                     record->action_id, 0) &
                  0xFF;
    duration = battle_evaluate_playback_length(&((ChildView *)record->primary_children[0])->record,
                                               stream_code, buffer);
    if (func_0020BFE4() != 0) {
        record_time0 = record->scheduled_time;
        time = *time_out - buffer[0];
        time = time & ((s32)~time >> 0x1F);
        if (time < record_time0) {
            time = record_time0;
        }
        target_time0 = target->scheduled_time;
        if ((time + buffer[0]) < target_time0) {
            time = target_time0 - buffer[0];
        }
    } else {
        time = *time_out;
        record_time1 = record->scheduled_time;
        time = time & ((s32)~time >> 0x1F);
        if (time < record_time1) {
            time = record_time1;
        }
    }
    selector_id = battle_actor_find_weapon(record);
    field_code = 0;
    if (selector_id != 0) {
        field_code = equipment_get_element(selector_id);
    }
    record_time2 = record->scheduled_time;
    if (record_time2 < time) {
        record_time2 = time;
    }
    record->scheduled_time = record_time2;
    loaded = attack_schedule()->minimum_time;
    if (loaded < (u32)record_time2)
        latest_time = record_time2;
    else
        latest_time = loaded;
    record->scheduled_time = latest_time;
    if (lc_group_primary())
        battle_command_insert_actor_only(0x1C, (s32)latest_time, record);
    time = record->scheduled_time;
    record->actions_used = (record->actions_used + 1);
    source_value = battle_compute_accuracy_power(record);
    check_value = battle_compute_hit_chance(record, target, source_value,
                                            battle_compute_evasion_power(target));
    sample0 = rand();
    sample1 = rand();
    check_value =
        (u32)((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | rand()) % 100) < check_value;
    if (lc_group_primary())
        battle_command_insert_1_payload_word(0x3E, time, record, field_code & 0xFF);
    if (func_0020BFE4() != 0) {
        if (lc_group_primary())
            battle_command_insert_3_payload_words(6, time, record, 0xFF, stream_code,
                                                  record->action_id);
    } else {
        if (lc_group_primary())
            battle_command_insert_3_payload_words(6, time, record, 0, 0, record->action_id);
        duration = 0xF;
        buffer[0] = 0xA;
    }
    end_time = time + duration;
    first_time = time + buffer[0];
    {
        s32 travel = 0, shift;
        if (func_0020BFE4()) {
            travel = record->formation_row - target->formation_row;
            if (travel < 0)
                travel = -travel;
        }
        shift = lc_group_impact(time + buffer[0] + travel);
        time += shift;
        end_time += shift;
        first_time += shift;
    }
    if (func_0020BFE4() != 0) {
        source_code0 = battle_roster_find_actor_index(record);
        if (lc_group_primary())
            battle_command_insert_4_payload_words(0x17, time + buffer[0], 0, 0x5E,
                                                  field_code & 0xFF, source_code0,
                                                  battle_roster_find_actor_index(target));
    }
    value = battle_resolve_single_attack_amount(record, target, 0, 0, 0);
    if (check_value != 0) {
        if (func_0020BFE4() != 0) {
            record58_0 = record->formation_row;
            target58_0 = target->formation_row;
            distance = record58_0 - target58_0;
            if (distance <= 0) {
                distance = target58_0 - record58_0;
            }
        } else {
            distance = 0;
        }
        check_value = battle_actor_roll_luck_advantage(record, target);
        if (check_value != 0) {
            if (func_0020BFE4() != 0) {
                battle_command_insert_actor_only(0x33, (time + buffer[0] + distance) - 0xA, target);
            }
            battle_command_insert_2_payload_words(0x34, time + buffer[0] + distance, target, 0xFF,
                                                  field_code & 0xFF);
            value *= 2;
        }
        if (selector_id != 0) {
            aux_value = equipment_get_inflict_flags(selector_id);
        }
        code_byte = field_code & 0xFF;
        if (code_byte == 2) {
            secondary_selector = 2;
        } else {
            secondary_selector = 0 - ((aux_value & 0xFF) != 8);
        }
        if (secondary_selector != -1) {
            secondary_result = battle_find_triggered_class_change(target, secondary_selector);
        }
        aux_value = 0;
        if (secondary_result == 0) {
            aux_value = battle_compute_unblocked_weapon_inflict_mask(record, target);
        }
        action_byte = field_code & 0xFF;
        if (check_value != 0) {
            adjust = battle_actor_can_shift_back_row(target);
        } else {
            adjust = 0;
        }
        battle_actor_schedule_damage(target, 0, time + buffer[0] + distance, value, action_byte,
                                     aux_value & 0xFF, 1, adjust);
        if (func_0020BFE4() != 0) {
            source_code1 = battle_roster_find_actor_index(record);
            battle_command_insert_4_payload_words(0x17, (time + buffer[0] + distance) - 3, 0, 0x5D,
                                                  field_code & 0xFF, source_code1,
                                                  battle_roster_find_actor_index(target));
        }
        if ((battle_actor_is_absent_or_has_flag_0(target) != 0) &&
            (battle_actor_is_side_zero(record) != 0) &&
            (battle_actor_secondary_class_is_one(record) == 0)) {
            increment = battle_compute_alignment_delta(record, target);
            if (increment != 0) {
                record->alignment = (record->alignment + increment);
                battle_command_insert_1_payload_word(0x3F, time + buffer[0] + distance, record,
                                                     increment);
            }
        }
        if ((secondary_result != 0) && (battle_actor_is_absent_or_has_flag_0(target) == 0) &&
            (battle_actor_has_flag_1(target) == 0)) {
            battle_schedule_and_apply_secondary_class_change(target, time + buffer[0] + distance,
                                                             secondary_result);
            target_time2 = target->scheduled_time;
            if (end_time < target_time2) {
                end_time = target_time2;
                goto merge_end_time;
            }
        } else {
            goto merge_end_time;
        }
    } else {
        aux_value = battle_art_get_class_response_byte(target->primary_class_id.word,
                                                       target->secondary_class_id.word) &
                    0xFF;
        if (func_0020BFE4() != 0) {
            record58_1 = record->formation_row;
            target58_1 = target->formation_row;
            offset = record58_1 - target58_1;
            if (offset <= 0) {
                offset = target58_1 - record58_1;
            }
        } else {
            offset = 4;
        }
        offset = offset - ((battle_art_get_class_response_byte(record->primary_class_id.word,
                                                               record->secondary_class_id.word) &
                            0xFF)
                               ? 4
                               : 3);
        check_value = time + buffer[0] + offset;
        battle_command_insert_1_payload_word(0xE, check_value, target, 0xFF);
        value = battle_evaluate_playback_length(&((ChildView *)target->primary_children[0])->record,
                                                ((0 - (aux_value == 0)) & 0x17) | 0x15, 0);
        if ((battle_art_get_class_response_byte(target->primary_class_id.word,
                                                target->secondary_class_id.word) &
             0xFF) &&
            (func_0020BFE4() != 0)) {
            if (battle_actor_is_side_one(target) != 0) {
                event_selector = 0x60;
            } else {
                event_selector = 0x5F;
            }
            source_code2 = battle_roster_find_actor_index(record);
            battle_command_insert_4_payload_words(0x17, check_value, 0, event_selector,
                                                  field_code & 0xFF, source_code2,
                                                  battle_roster_find_actor_index(target));
        }
        battle_command_insert_1_payload_word(0xF, check_value + value, target, 0xFF);
        bridge_data = &((ChildView *)target->primary_children[0])->record;
        bridge_selector = 0x18;
        if (aux_value != 0) {
            bridge_selector = 0x16;
        }
        value += battle_evaluate_playback_length(bridge_data, bridge_selector, 0);
        target->scheduled_time = check_value + value;
    merge_end_time:
        target_time3 = target->scheduled_time;
        if (end_time < target_time3) {
            end_time = target_time3;
        }
    }
    tail_end = end_time - first_time;
    tail_pre = buffer[0];
    attack_timing(record)->duration[1] = tail_end;
    /* These accesses retain the three retail post-store field reloads. */
    tail_duration = ((volatile AttackTiming *)attack_timing(record))->duration[1];
    attack_timing(record)->duration[0] = tail_pre;
    tail_first = ((volatile AttackTiming *)attack_timing(record))->duration[0];
    tail_last = ((volatile AttackTiming *)attack_timing(record))->duration[1];
    result = 1;
    attack_timing(record)->duration[2] = 0;
    record->scheduled_time = time + tail_duration;
    *time_out = time + tail_first + tail_last;
    return result;
}
