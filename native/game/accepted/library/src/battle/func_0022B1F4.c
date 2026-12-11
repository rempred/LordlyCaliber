#include "game/battle_roster_record.h"
#include "game/combat_selector.h"
#include "game/combat_evaluator.h"
#include "game/battle_record_flag.h"
#include "game/battle_art_lookup.h"
#include "game/class_field_lookups.h"
#include "common/types.h"

typedef float f32;

typedef struct {
    s32 words[20];
} LocalCopy;

/* Retail clears six words beside the 80-byte work copy. The sentinel walk
 * retains that layout; a bound on all runtime program lengths is not inferred. */
typedef struct {
    union {
        LocalCopy copy;
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } state;
    s32 buffer[6];
} LocalData;

unsigned int func_00022e60(void);
s32 equipment_get_element(s32);
s32 func_00201798(s32, s32, s32, s32);
s32 func_0020BFE4(void);
u16 battle_actor_find_weapon(void *);
void *battle_roster_lookup_actor(unsigned int index);
s32 battle_roster_find_actor_index(void *);
void func_0021D200(s32, s32, void *);
void func_0021D230(s32, s32, void *, s32);
void func_0021D25C(s32, s32, void *, s32, s32);
void func_0021D28C(s32, s32, void *, s32, s32, s32);
void func_0021D2C0(s32, s32, void *, s32, s32, s32, s32);
s32 func_0022257C(void *, s32, s32 *);
s32 battle_actor_can_shift_back_row(void *);
void battle_actor_schedule_damage(void *, s32, s32, s32, s32, u8, s32, s32);
int battle_compute_alignment_delta(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_physical_attack_power(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
void memset_00023780(void *, s32);
int rand(void);

s32 func_0022B1F4(BattleRosterRecord *sourceWords, s32 *outWord)
{
    LocalData data;
    u32 actionByte;
    s32 *last;
    s32 missMask;
    u32 earlyLoaded, defaultLoaded, loaded;
    s32 *outputWord;
    s32 entryCount;
    s32 anim_duration;
    s32 return_duration;
    s32 window_start;
    s32 window_end;
    u8 weapon_element;
    u8 target_col;
    u8 target_row;
    u8 secondary_class_change;
    s32 is_critical;
    s32 damage_amount;
    u8 *hit_scan_ptr;
    s32 art_mode;
    s32 miss_fx_id;
    BattleRosterRecord *target_actor;
    s32 target_sched_time;
    s32 min_start_time;
    s32 weapon_id;
    s32 evade_end_time;
    s32 idle_art_id;
    s32 attacker_accuracy;
    u32 rand_hi;
    s32 special_start_time;
    s32 last_hit_time;
    s32 multi_accuracy;
    s32 action_base_time;
    s32 miss_base_time;
    s32 evade_recover_time;
    s32 step_anim_time;
    u32 rand_mid;
    s32 can_guard;
    s32 start_time;
    s32 hit_react_duration;
    s32 attack_begin_time;
    s32 child_record_ptr;
    s32 move_child_ptr;
    s32 target_index;
    s32 attack_art_id;
    s32 eval_duration;
    s32 target_child_ptr;
    s32 recovery_delta;
    s32 hit_offset;
    s32 status_end_time;
    s32 target_end_time;
    s32 active_window;
    s32 next_out_time;
    s32 fx_end_time;
    s32 recover_anim_id;
    /* The three-record walk and buffer walk reuse this real index. */
    s32 index;
    s32 multi_hit_count;
    s32 approach_time;
    s32 result_flag;
    s32 sched_time;
    s32 early_sched_time;
    s32 recordWord6C;
    s32 fx_duration;
    s32 idle_sched_time;
    s32 crit_bonus;
    u32 multi_hit_chance;
    u32 hit_flag;
    u32 clamped_attack_time;
    u32 clamped_early_time;
    u32 clamped_idle_time;
    u8 action_category;
    u32 alignment_delta;

    outputWord = outWord;
    secondary_class_change = 0;
    action_category = (*(u8 *)((s8 *)((((*(s32 *)((s8 *)(sourceWords) + (0x7C))) * 0x10) + 0x80190000)) + (-0x557E)));
    memset_00023780(&data.buffer[0], 0x18);
    approach_time = 0;
    /* Zero before use, after buffer/offset initialization. This order retains
     * the original entry stores under the pinned compiler. */
    return_duration = 0;
    target_index = func_00233ED4(sourceWords);
    (*(s32 *)((s8 *)(sourceWords) + (0x68))) = target_index;
    if (target_index < 0) {
        early_sched_time = (sourceWords->scheduled_time);
        min_start_time = *outputWord;
        if (early_sched_time < min_start_time) {
            early_sched_time = min_start_time;
        }
        earlyLoaded = *(u32 *)0x801CE8C0;
        (sourceWords->scheduled_time) = early_sched_time;
        earlyLoaded = *(u32 *)(earlyLoaded + 0x828);
        if (earlyLoaded < (u32)early_sched_time) {
            clamped_early_time = (u32)early_sched_time;
        } else {
            clamped_early_time = earlyLoaded;
        }
        (sourceWords->scheduled_time) = (s32)clamped_early_time;
        func_0021D200(0x1C, (s32)clamped_early_time, sourceWords);
        recordWord6C = (sourceWords->actions_used);
        next_out_time = (sourceWords->scheduled_time);
        recordWord6C += 1;
        (sourceWords->actions_used) = recordWord6C;
        *outputWord = next_out_time;
        return 0;
    } else if (action_category == 0) {
        start_time = *outputWord;
        idle_sched_time = (sourceWords->scheduled_time);
        start_time = start_time & ((s32)~start_time >> 0x1F);
        if (start_time < idle_sched_time) {
            start_time = idle_sched_time;
        }
        if (idle_sched_time < start_time) {
            idle_sched_time = start_time;
        }
        defaultLoaded = *(u32 *)0x801CE8C0;
        (sourceWords->scheduled_time) = idle_sched_time;
        defaultLoaded = *(u32 *)(defaultLoaded + 0x828);
        if (defaultLoaded < (u32)idle_sched_time) {
            clamped_idle_time = (u32)idle_sched_time;
        } else {
            clamped_idle_time = defaultLoaded;
        }
        (sourceWords->scheduled_time) = (s32)clamped_idle_time;
        func_0021D200(0x1C, (s32)clamped_idle_time, sourceWords);
        start_time = (sourceWords->scheduled_time);
        (sourceWords->actions_used) = (s32)((sourceWords->actions_used) + 1);
        if (func_0020BFE4() != 0) {
            child_record_ptr = (*(s32 *)((s8 *)(sourceWords) + (0)));
            data.state.copy = *(LocalCopy *)(child_record_ptr + 0x44);
            idle_art_id = func_00201798((sourceWords->primary_class_id.word), (sourceWords->secondary_class_id.word), (*(s32 *)((s8 *)(sourceWords) + (0x7C))), 0) & 0xFF;
            func_001F0E64(&data.state.record, idle_art_id);
            anim_duration = func_001F197C(sourceWords, &data.state.evaluator, 0);
            func_0021D25C(0x1D, start_time, sourceWords, 0xFF, idle_art_id);
        } else {
            anim_duration = 0xA;
        }
        if (func_0020BFE4() == 0) {
            func_0021D28C(0x36, start_time, sourceWords, 0xE, 0, (*(s32 *)((s8 *)(sourceWords) + (0x7C))));
        }
        (*(s32 *)((s8 *)(sourceWords) + (0x88))) = anim_duration;
        (*(s32 *)((s8 *)(sourceWords) + (0x84))) = 0;
        (*(s32 *)((s8 *)(sourceWords) + (0x8C))) = 0;
        (sourceWords->scheduled_time) = (s32)(start_time + anim_duration);
        next_out_time = start_time + (*(s32 *)((s8 *)(sourceWords) + (0x88)));
        *outputWord = next_out_time;
        return 1;
    } else {
        target_actor = battle_roster_lookup_actor(target_index);
        target_col = (*(u8 *)((s8 *)(target_actor) + (0x57)));
        target_row = (*(u8 *)((s8 *)(target_actor) + (0x5B)));
        if (func_0020BFE4() != 0) {
            approach_time = func_0022222C(sourceWords, target_actor, (*(s32 *)((s8 *)(sourceWords) + (0x5C))), (*(s32 *)((s8 *)(sourceWords) + (0x64))));
            if (battle_actor_secondary_class_is_71_or_72(sourceWords) != 0) {
                approach_time -= 0xF;
            }
        }
        sched_time = (sourceWords->scheduled_time);
        start_time = *outputWord - approach_time;
        start_time = start_time & ((s32)~start_time >> 0x1F);
        if (start_time < sched_time) {
            start_time = sched_time;
        }
        target_sched_time = (*(s32 *)((s8 *)(target_actor) + (0x94)));
        if ((start_time + approach_time) < target_sched_time) {
            start_time = target_sched_time - approach_time;
        }
        if (sched_time < start_time) {
            sched_time = start_time;
        }
        loaded = *(u32 *)0x801CE8C0;
        (sourceWords->scheduled_time) = sched_time;
        loaded = *(u32 *)(loaded + 0x828);
        if (loaded < (u32)sched_time) {
            clamped_attack_time = (u32)sched_time;
        } else {
            clamped_attack_time = loaded;
        }
        (sourceWords->scheduled_time) = (s32)clamped_attack_time;
        func_0021D200(0x1C, (s32)clamped_attack_time, sourceWords);
        start_time = (sourceWords->scheduled_time);
        (sourceWords->actions_used) = (s32)((sourceWords->actions_used) + 1);
        if (func_0020BFE4() != 0) {
            if (battle_actor_secondary_class_is_one(sourceWords) != 0) {
                func_0021D28C(3, start_time, sourceWords, 0xFF, (*(s32 *)((s8 *)(sourceWords) + (0x68))), 5);
            } else {
                func_0021D28C(2, start_time, sourceWords, 0xFF, (*(s32 *)((s8 *)(sourceWords) + (0x68))), 5);
            }
            if (class_get_movement_type(sourceWords->primary_class_id.bytes.low,
                                        sourceWords->secondary_class_id.bytes.low) != 1) {
                move_child_ptr = (*(s32 *)((s8 *)(sourceWords) + (0)));
                data.state.copy = *(LocalCopy *)(move_child_ptr + 0x44);
                func_001F0E64(&data.state.record, 6);
                step_anim_time = func_001F197C(sourceWords, &data.state.evaluator, 0);
                func_0021D25C(5, start_time + approach_time, sourceWords, 0xFF, 6);
                approach_time += step_anim_time;
            }
        }
        attacker_accuracy = func_002361EC(sourceWords);
        hit_flag = battle_compute_hit_chance(sourceWords, target_actor, attacker_accuracy, battle_compute_evasion_power(target_actor));
        rand_hi = rand();
        rand_mid = rand();
        hit_flag = (u32)((((rand_hi << 0x12) & 0x0C000000) | (rand_mid << 0xF) | rand()) % 100) < hit_flag;
        data.state.copy = *(LocalCopy *)((u8 *)sourceWords->primary_children[0] + 0x44);
        art_mode = 0;
        if (hit_flag == 0) {
            if (func_00201584((*(s32 *)((s8 *)(target_actor) + (0x48))), (*(s32 *)((s8 *)(target_actor) + (0x4C)))) & 0xFF) {
                art_mode = 2;
            } else {
                art_mode = 1;
            }
        }
        attack_art_id = func_00201798((sourceWords->primary_class_id.word), (sourceWords->secondary_class_id.word), (*(s32 *)((s8 *)(sourceWords) + (0x7C))), art_mode);
        func_001F0E64(&data.state.record, attack_art_id & 0xFF);
        eval_duration = func_001F197C(sourceWords, &data.state.evaluator, &data.buffer[0]);
        entryCount = 0;
        anim_duration = eval_duration;
        if (data.buffer[0] >= 0) {
            hit_scan_ptr = (u8 *)&data;
            do {
                hit_scan_ptr += 4;
                entryCount += 1;
            } while ((*(s32 *)((s8 *)(hit_scan_ptr) + (0x50))) >= 0);
        }
        if (func_0020BFE4() != 0) {
            if (battle_actor_secondary_class_is_71_or_72(sourceWords) != 0) {
                func_0021D200(0x22, start_time + approach_time, sourceWords);
                approach_time += 5;
                special_start_time = start_time + approach_time;
                func_0021D28C(0x21, special_start_time, sourceWords, 0xFF, attack_art_id & 0xFF, (*(s32 *)((s8 *)(sourceWords) + (0x68))));
                func_0021D25C(5, special_start_time + data.buffer[0], sourceWords, 0xFF, 0xFF);
            } else {
                if (hit_flag != 0) {
                    func_0021D28C(6, start_time + approach_time, sourceWords, 0xFF, attack_art_id & 0xFF, (*(s32 *)((s8 *)(sourceWords) + (0x7C))));
                } else {
                    func_0021D28C(7, start_time + approach_time, sourceWords, 0xFF, attack_art_id & 0xFF, (*(s32 *)((s8 *)(sourceWords) + (0x7C))));
                }
            }
        } else {
            if (hit_flag != 0) {
                func_0021D28C(6, start_time + approach_time, sourceWords, 0, 0, (*(s32 *)((s8 *)(sourceWords) + (0x7C))));
            } else {
                func_0021D28C(7, start_time + approach_time, sourceWords, 0, 0, (*(s32 *)((s8 *)(sourceWords) + (0x7C))));
            }
            anim_duration = 0xF;
            data.buffer[0] = 0xA;
        }
        attack_begin_time = start_time + approach_time;
        window_start = attack_begin_time;
        window_end = attack_begin_time + anim_duration;
        weapon_id = battle_actor_find_weapon(sourceWords) & 0xFFFF;
        if (weapon_id != 0) {
            weapon_element = equipment_get_element(weapon_id);
        } else {
            weapon_element = 0;
        }
        last_hit_time = start_time + approach_time + data.buffer[entryCount - 1];
        if (hit_flag != 0) {
            func_0021D230(0x3E, last_hit_time, sourceWords, weapon_element);
            if (func_0020BFE4() != 0) {
                func_0021D2C0(0x17, last_hit_time, 0, 0x5D, (s32)weapon_element, battle_roster_find_actor_index(sourceWords), (*(s32 *)((s8 *)(sourceWords) + (0x68))));
            }
            if (last_hit_time < window_start) {
                window_start = last_hit_time;
            }
            if (func_0020BFE4() != 0) {
                fx_duration = 0x19;
            } else {
                fx_duration = 5;
            }
            fx_end_time = fx_duration + last_hit_time;
            if (window_end < fx_end_time) {
                window_end = fx_end_time;
            }
        } else if (func_00201584((*(s32 *)((s8 *)(target_actor) + (0x48))), (*(s32 *)((s8 *)(target_actor) + (0x4C)))) & 0xFF) {
            if (battle_actor_is_side_one(target_actor) != 0) {
                miss_fx_id = 0x60;
            } else {
                miss_fx_id = 0x5F;
            }
            if (func_0020BFE4() != 0) {
                func_0021D2C0(0x17, last_hit_time, 0, miss_fx_id, (s32)weapon_element, battle_roster_find_actor_index(sourceWords), (*(s32 *)((s8 *)(sourceWords) + (0x68))));
            }
            if (last_hit_time < window_start) {
                window_start = last_hit_time;
            }
            missMask = 0xF;
            if (func_0020BFE4() == 0) missMask = 0;
            missMask |= 5;
            fx_end_time = last_hit_time + missMask;
            if (window_end < fx_end_time) {
                window_end = fx_end_time;
            }
        }
        multi_hit_count = 0;
        if (hit_flag != 0) {
            is_critical = battle_actor_roll_luck_advantage(sourceWords, target_actor);
            if (battle_actor_secondary_class_is_one(sourceWords) != 0) {
                index = 0;
                do {
                    if (sourceWords->primary_children[index] != 0) {
                        multi_accuracy = func_002361EC(sourceWords);
                        multi_hit_chance = battle_compute_hit_chance(sourceWords, target_actor, multi_accuracy, battle_compute_evasion_power(target_actor));
                        multi_hit_count += ((s32)func_00022e60() % 100) < (s32)multi_hit_chance;
                    }
                    index += 1;
                } while ((u32)index < 3U);
                damage_amount = battle_compute_attack_amount(sourceWords, target_actor, (f32)(s32)((f32)battle_compute_physical_attack_power(sourceWords, target_actor) * (*(f32 *)((s8 *)(((multi_hit_count * 4) + 0x801F0000)) + (0x68D0)))), 0, 0, 0);
            } else {
                damage_amount = battle_resolve_single_attack_amount(sourceWords, target_actor, 0, 0, 0);
            }
            hit_react_duration = func_0022257C((u8 *)target_actor->primary_children[0] + 0x44, 0x11, 0);
            for (index = 0; index < entryCount - 1; index++) {
                if (battle_actor_has_flag_1(target_actor) != 0) {
                    func_0021D230(0x2D, start_time + approach_time + data.buffer[index], target_actor, 0xFFU);
                } else {
                    func_0021D25C(0x1D, start_time + approach_time + data.buffer[index], target_actor, 0xFF, 0x11);
                    {
                        s32 nextWord = data.buffer[index + 1];
                        hit_offset = data.buffer[index];
                        if (hit_react_duration < (nextWord - hit_offset)) {
                            func_0021D25C(0x1D, start_time + approach_time + hit_offset + hit_react_duration, target_actor, 0xFF, 0x12);
                        }
                    }
                }
            }
            if (is_critical != 0) {
                if (func_0020BFE4() != 0) {
                    func_0021D200(0x33, (start_time + approach_time + data.buffer[entryCount - 1]) - 0xA, target_actor);
                }
                func_0021D25C(0x34, start_time + approach_time + data.buffer[entryCount - 1], target_actor, 0xFF, (s32)weapon_element);
                damage_amount *= 2;
            }
            if (weapon_element == 2) {
                secondary_class_change = battle_find_triggered_class_change(target_actor, 2);
            }
            actionByte = weapon_element;
            {
                /* Keep the actual copy-tail base local to this block. Folding
                 * it into the index expression changes the call delay slots. */
                s32 *copyTailBase = (s32 *)((u8 *)&data + 76);
                last = copyTailBase + entryCount;
            }
            hit_flag = func_00237890(sourceWords, target_actor);
            if (is_critical != 0) {
                crit_bonus = battle_actor_can_shift_back_row(target_actor);
            } else {
                crit_bonus = 0;
            }
            action_base_time = start_time + approach_time;
            battle_actor_schedule_damage(target_actor, 0, action_base_time + *last, damage_amount, actionByte, hit_flag & 0xFF, 1, crit_bonus);
            if ((battle_actor_is_absent_or_has_flag_0(target_actor) != 0) && (battle_actor_is_side_zero(sourceWords) != 0) && (battle_actor_secondary_class_is_one(sourceWords) == 0)) {
                alignment_delta = battle_compute_alignment_delta(sourceWords, target_actor);
                if (alignment_delta != 0) {
                    (sourceWords->alignment) = (u8)((sourceWords->alignment) + alignment_delta);
                    func_0021D230(0x3F, action_base_time + anim_duration, sourceWords, alignment_delta);
                }
            }
            if ((secondary_class_change != 0) && (battle_actor_is_absent_or_has_flag_0(target_actor) == 0) && (battle_actor_has_flag_1(target_actor) == 0)) {
                func_0023431C(target_actor, start_time + approach_time + data.buffer[entryCount - 1], secondary_class_change);
                status_end_time = (*(s32 *)((s8 *)(target_actor) + (0x94)));
                if (window_end < status_end_time) {
                    window_end = status_end_time;
                    goto hit_bound_update;
                }
                goto after_bound_update;
            }
/* Keep the genuine hit and terminal joins separate. The pinned compiler
 * merges their tail after reload allocation; an early goto changes the later
 * spill registers and prevents the publication stores from merging. */
hit_bound_update:
            target_end_time = (*(s32 *)((s8 *)(target_actor) + (0x94)));
            if (window_end < target_end_time) {
                window_end = target_end_time;
            }
            goto after_bound_update;
        } else {
            can_guard = func_00201584((*(s32 *)((s8 *)(target_actor) + (0x48))), (*(s32 *)((s8 *)(target_actor) + (0x4C)))) & 0xFF;
            data.state.copy = *(LocalCopy *)((u8 *)target_actor->primary_children[0] + 0x44);
            func_001F0E64(&data.state.record, ((0 - (can_guard == 0)) & 0x17) | 0x15);
            hit_flag = func_001F197C(target_actor, &data.state.evaluator, 0);
            miss_base_time = start_time + approach_time;
            func_0021D230(0xE, miss_base_time + data.buffer[0], target_actor, 0xFFU);
            target_child_ptr = (*(s32 *)((s8 *)(target_actor) + (0)));
            evade_recover_time = miss_base_time + data.buffer[entryCount - 1] + hit_flag;
            data.state.copy = *(LocalCopy *)(target_child_ptr + 0x44);
            recover_anim_id = 0x18;
            if (can_guard != 0) {
                recover_anim_id = 0x16;
            }
            func_001F0E64(&data.state.record, recover_anim_id);
            step_anim_time = func_001F197C(target_actor, &data.state.evaluator, 0);
            func_0021D230(0xF, evade_recover_time, target_actor, 0xFFU);
            hit_flag += step_anim_time;
            evade_end_time = evade_recover_time + hit_flag;
            if ((*(s32 *)((s8 *)(target_actor) + (0x94))) < evade_end_time) {
                (*(s32 *)((s8 *)(target_actor) + (0x94))) = evade_end_time;
            }
block_149:
            target_end_time = (*(s32 *)((s8 *)(target_actor) + (0x94)));
            if (window_end < target_end_time) {
                window_end = target_end_time;
            }
        }
after_bound_update:
        if (func_0020BFE4() != 0) {
            return_duration = func_002223E0(sourceWords, target_actor, target_col, target_row, (*(s32 *)((s8 *)(sourceWords) + (0x5C))), (*(s32 *)((s8 *)(sourceWords) + (0x64))));
            func_0021D25C(8, start_time + approach_time + anim_duration, sourceWords, 0xFF,
                          ((sourceWords->secondary_class_id.word) == 0x4A) ? 7 : 0xB);
            func_0021D25C(9, start_time + approach_time + anim_duration + return_duration, sourceWords, 0xFF, 0xC);
        }
        (*(s32 *)((s8 *)(sourceWords) + (0x84))) = approach_time;
        active_window = window_end - window_start;
        (*(s32 *)((s8 *)(sourceWords) + (0x88))) = active_window;
        recovery_delta = (anim_duration + return_duration) - active_window;
        (*(s32 *)((s8 *)(sourceWords) + (0x8C))) = recovery_delta;
        if (recovery_delta < 0) {
            (*(s32 *)((s8 *)(sourceWords) + (0x8C))) = 0;
        }
        result_flag = 1;
        (sourceWords->scheduled_time) = (s32)(start_time + approach_time + anim_duration + return_duration);
        next_out_time = start_time + (*(s32 *)((s8 *)(sourceWords) + (0x84))) + (*(s32 *)((s8 *)(sourceWords) + (0x88)));
    }
    *outputWord = next_out_time;
    return 1;
}
