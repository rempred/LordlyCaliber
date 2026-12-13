#include "battle-state.h"
#include "game/combat_selector.h"
#include "game/combat_evaluator.h"
#include "game/battle_art_lookup.h"
#include "game/class_field_lookups.h"
#include "game/battle_child_sprite.h"
/* Adapted from accepted func_0022B1F4.c, SHA256 a6364c3f14c73b545e13f0fd8bab11ebca66f92efd46dd04dd461aae0703a2bb.
 * The original source remains unchanged. */

extern const float g_melee_power_factors[];
typedef float f32;

/* Retail clears six words beside the 80-byte work copy. The sentinel walk
 * retains that layout; a bound on all runtime program lengths is not inferred. */
typedef struct {
    union {
        ChildPose copy;
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } state;
    s32 buffer[6];
} LocalData;
unsigned int func_00022e60(void);
s32 lc_group_animation(s32, s32, s32, s32);
s32 func_0020BFE4();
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
int battle_compute_physical_attack_power(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
s32 memset_00023780(s32 *, s32);
int rand(void);
int lc_group_primary(void);
int lc_group_impact(int);
s32 lc_group_melee(BattleRosterRecord *sourceWords, s32 *outWord) {
    LocalData data;
    u32 actionByte;
    s32 *last;
    s32 missMask;
    u32 earlyLoaded, defaultLoaded, loaded;
    s32 *outputWord;
    s32 entryCount;
    s32 sp9C;
    s32 spA4;
    s32 spAC;
    s32 spB4;
    u8 spBF;
    u8 spC7;
    u8 spCF;
    u8 spD7;
    s32 spDC;
    s32 spE4;
    s32 var_a3_341;
    s32 var_s1_507;
    BattleRosterRecord *temp_v0_169;
    s32 temp_a0_203;
    s32 temp_a0_37;
    s32 temp_a0_446;
    s32 temp_a1_889;
    s32 temp_s0_125;
    s32 temp_s0_294;
    u32 temp_s0_303;
    s32 temp_s0_388;
    s32 temp_s0_459;
    s32 temp_s0_568;
    s32 temp_s0_754;
    s32 temp_s0_846;
    s32 temp_s0_856;
    s32 temp_s1_280;
    u32 temp_s1_305;
    s32 temp_s1_815;
    s32 temp_s6_230;
    s32 temp_s7_636;
    s32 temp_t1_440;
    ChildView *temp_v0_104;
    ChildView *temp_v0_257;
    s32 temp_v0_31;
    s32 temp_v0_352;
    s32 temp_v0_360;
    ChildView *temp_v0_854;
    s32 temp_v0_951;
    s32 temp_v1_665;
    s32 temp_v1_803;
    s32 temp_v1_895;
    s32 temp_v1_946;
    s32 var_a0_58;
    s32 var_a1_496;
    s32 var_a1_872;
    /* The three-record walk and buffer walk reuse this real index. */
    s32 index;
    s32 var_s5_548;
    s32 var_s8_30;
    s32 var_v0_63;
    s32 var_v1_193;
    s32 var_v1_36;
    s32 recordWord6C;
    s32 var_v1_491;
    s32 var_v1_69;
    s32 var_v1_742;
    u32 temp_s0_575;
    u32 temp_s3_301;
    u32 var_a1_219;
    u32 var_a1_47;
    u32 var_a1_87;
    u8 temp_s0_28;
    u32 temp_v0_771;
    outputWord = outWord;
    spD7 = 0;
    temp_s0_28 = lc_attack_records[sourceWords->action_id & 255].field_06[0];
    memset_00023780(&data.buffer[0], 0x18);
    var_s8_30 = 0;
    /* Zero before use, after buffer/offset initialization. This order retains
     * the original entry stores under the pinned compiler. */
    spA4 = 0;
    temp_v0_31 = battle_select_front_row_first_target_index(sourceWords);
    (*attack_target(sourceWords)) = temp_v0_31;
    if (temp_v0_31 < 0) {
        var_v1_36 = (sourceWords->scheduled_time);
        temp_a0_37 = *outputWord;
        if (var_v1_36 < temp_a0_37) {
            var_v1_36 = temp_a0_37;
        }
        (sourceWords->scheduled_time) = var_v1_36;
        earlyLoaded = attack_schedule()->minimum_time;
        if (earlyLoaded < (u32)var_v1_36) {
            var_a1_47 = (u32)var_v1_36;
        } else {
            var_a1_47 = earlyLoaded;
        }
        (sourceWords->scheduled_time) = (s32)var_a1_47;
        if (lc_group_primary())
            battle_command_insert_actor_only(0x1C, (s32)var_a1_47, sourceWords);
        recordWord6C = (sourceWords->actions_used);
        var_a0_58 = (sourceWords->scheduled_time);
        recordWord6C += 1;
        (sourceWords->actions_used) = recordWord6C;
        *outputWord = var_a0_58;
        return 0;
    } else if (temp_s0_28 == 0) {
        temp_s6_230 = *outputWord;
        var_v1_69 = (sourceWords->scheduled_time);
        temp_s6_230 = temp_s6_230 & ((s32)~temp_s6_230 >> 0x1F);
        if (temp_s6_230 < var_v1_69) {
            temp_s6_230 = var_v1_69;
        }
        if (var_v1_69 < temp_s6_230) {
            var_v1_69 = temp_s6_230;
        }
        (sourceWords->scheduled_time) = var_v1_69;
        defaultLoaded = attack_schedule()->minimum_time;
        if (defaultLoaded < (u32)var_v1_69) {
            var_a1_87 = (u32)var_v1_69;
        } else {
            var_a1_87 = defaultLoaded;
        }
        (sourceWords->scheduled_time) = (s32)var_a1_87;
        if (lc_group_primary())
            battle_command_insert_actor_only(0x1C, (s32)var_a1_87, sourceWords);
        temp_s6_230 = (sourceWords->scheduled_time);
        (sourceWords->actions_used) = (s32)((sourceWords->actions_used) + 1);
        if (func_0020BFE4() != 0) {
            temp_v0_104 = sourceWords->primary_children[0];
            data.state.copy = temp_v0_104->record;
            temp_s0_125 = lc_group_animation((sourceWords->primary_class_id.word),
                                             (sourceWords->secondary_class_id.word),
                                             sourceWords->action_id, 0) &
                          0xFF;
            func_001F0E64(&data.state.record, temp_s0_125);
            sp9C = func_001F197C(sourceWords, &data.state.evaluator, 0);
            if (lc_group_primary())
                battle_command_insert_2_payload_words(0x1D, temp_s6_230, sourceWords, 0xFF,
                                                      temp_s0_125);
        } else {
            sp9C = 0xA;
        }
        if (func_0020BFE4() == 0) {
            if (lc_group_primary())
                battle_command_insert_3_payload_words(0x36, temp_s6_230, sourceWords, 0xE, 0,
                                                      sourceWords->action_id);
        }
        attack_timing(sourceWords)->duration[1] = sp9C;
        attack_timing(sourceWords)->duration[0] = 0;
        attack_timing(sourceWords)->duration[2] = 0;
        (sourceWords->scheduled_time) = (s32)(temp_s6_230 + sp9C);
        var_a0_58 = temp_s6_230 + attack_timing(sourceWords)->duration[1];
        *outputWord = var_a0_58;
        return 1;
    } else {
        temp_v0_169 = battle_roster_lookup_actor(temp_v0_31);
        spC7 = (u8)temp_v0_169->formation_column;
        spCF = (u8)temp_v0_169->formation_row;
        if (func_0020BFE4() != 0) {
            var_s8_30 = battle_actor_compute_target_approach_time(
                sourceWords, temp_v0_169, (s32)sourceWords->world_x, (s32)sourceWords->world_z);
            if (battle_actor_secondary_class_is_71_or_72(sourceWords) != 0) {
                var_s8_30 -= 0xF;
            }
        }
        var_v1_193 = (sourceWords->scheduled_time);
        temp_s6_230 = *outputWord - var_s8_30;
        temp_s6_230 = temp_s6_230 & ((s32)~temp_s6_230 >> 0x1F);
        if (temp_s6_230 < var_v1_193) {
            temp_s6_230 = var_v1_193;
        }
        temp_a0_203 = temp_v0_169->scheduled_time;
        if ((temp_s6_230 + var_s8_30) < temp_a0_203) {
            temp_s6_230 = temp_a0_203 - var_s8_30;
        }
        if (var_v1_193 < temp_s6_230) {
            var_v1_193 = temp_s6_230;
        }
        (sourceWords->scheduled_time) = var_v1_193;
        loaded = attack_schedule()->minimum_time;
        if (loaded < (u32)var_v1_193) {
            var_a1_219 = (u32)var_v1_193;
        } else {
            var_a1_219 = loaded;
        }
        (sourceWords->scheduled_time) = (s32)var_a1_219;
        if (lc_group_primary())
            battle_command_insert_actor_only(0x1C, (s32)var_a1_219, sourceWords);
        temp_s6_230 = (sourceWords->scheduled_time);
        (sourceWords->actions_used) = (s32)((sourceWords->actions_used) + 1);
        if (func_0020BFE4() != 0) {
            if (battle_actor_secondary_class_is_one(sourceWords) != 0) {
                if (lc_group_primary())
                    battle_command_insert_3_payload_words(3, temp_s6_230, sourceWords, 0xFF,
                                                          (*attack_target(sourceWords)), 5);
            } else {
                if (lc_group_primary())
                    battle_command_insert_3_payload_words(2, temp_s6_230, sourceWords, 0xFF,
                                                          (*attack_target(sourceWords)), 5);
            }
            if (class_get_movement_type(sourceWords->primary_class_id.bytes.low,
                                        sourceWords->secondary_class_id.bytes.low) != 1) {
                temp_v0_257 = sourceWords->primary_children[0];
                data.state.copy = temp_v0_257->record;
                func_001F0E64(&data.state.record, 6);
                temp_s1_280 = func_001F197C(sourceWords, &data.state.evaluator, 0);
                if (lc_group_primary())
                    battle_command_insert_2_payload_words(5, temp_s6_230 + var_s8_30, sourceWords,
                                                          0xFF, 6);
                var_s8_30 += temp_s1_280;
            }
        }
        temp_s0_294 = battle_compute_accuracy_power(sourceWords);
        temp_s3_301 = battle_compute_hit_chance(sourceWords, temp_v0_169, temp_s0_294,
                                                battle_compute_evasion_power(temp_v0_169));
        temp_s0_303 = rand();
        temp_s1_305 = rand();
        temp_s3_301 = (u32)((((temp_s0_303 << 0x12) & 0x0C000000) | (temp_s1_305 << 0xF) | rand()) %
                            100) < temp_s3_301;
        data.state.copy = ((ChildView *)sourceWords->primary_children[0])->record;
        var_a3_341 = 0;
        if (temp_s3_301 == 0) {
            if (battle_art_get_class_response_byte(temp_v0_169->primary_class_id.word,
                                                   temp_v0_169->secondary_class_id.word) &
                0xFF) {
                var_a3_341 = 2;
            } else {
                var_a3_341 = 1;
            }
        }
        temp_v0_352 = lc_group_animation((sourceWords->primary_class_id.word),
                                         (sourceWords->secondary_class_id.word),
                                         sourceWords->action_id, var_a3_341);
        func_001F0E64(&data.state.record, temp_v0_352 & 0xFF);
        temp_v0_360 = func_001F197C(sourceWords, &data.state.evaluator, &data.buffer[0]);
        entryCount = 0;
        sp9C = temp_v0_360;
        while (data.buffer[entryCount] >= 0)
            ++entryCount;
        if (func_0020BFE4() != 0) {
            if (battle_actor_secondary_class_is_71_or_72(sourceWords) != 0) {
                if (lc_group_primary())
                    battle_command_insert_actor_only(0x22, temp_s6_230 + var_s8_30, sourceWords);
                var_s8_30 += 5;
                temp_s0_388 = temp_s6_230 + var_s8_30;
                if (lc_group_primary())
                    battle_command_insert_3_payload_words(0x21, temp_s0_388, sourceWords, 0xFF,
                                                          temp_v0_352 & 0xFF,
                                                          (*attack_target(sourceWords)));
                if (lc_group_primary())
                    battle_command_insert_2_payload_words(5, temp_s0_388 + data.buffer[0],
                                                          sourceWords, 0xFF, 0xFF);
            } else {
                if (temp_s3_301 != 0) {
                    if (lc_group_primary())
                        battle_command_insert_3_payload_words(6, temp_s6_230 + var_s8_30,
                                                              sourceWords, 0xFF, temp_v0_352,
                                                              sourceWords->action_id);
                } else {
                    if (lc_group_primary())
                        battle_command_insert_3_payload_words(7, temp_s6_230 + var_s8_30,
                                                              sourceWords, 0xFF, temp_v0_352,
                                                              sourceWords->action_id);
                }
            }
        } else {
            if (temp_s3_301 != 0) {
                if (lc_group_primary())
                    battle_command_insert_3_payload_words(6, temp_s6_230 + var_s8_30, sourceWords,
                                                          0, 0, sourceWords->action_id);
            } else {
                if (lc_group_primary())
                    battle_command_insert_3_payload_words(7, temp_s6_230 + var_s8_30, sourceWords,
                                                          0, 0, sourceWords->action_id);
            }
            sp9C = 0xF;
            data.buffer[0] = 0xA;
        }
        temp_t1_440 = temp_s6_230 + var_s8_30;
        spAC = temp_t1_440;
        spB4 = temp_t1_440 + sp9C;
        temp_a0_446 = battle_actor_find_weapon(sourceWords) & 0xFFFF;
        if (temp_a0_446 != 0) {
            spBF = equipment_get_element(temp_a0_446);
        } else {
            spBF = 0;
        }
        temp_s0_459 = temp_s6_230 + var_s8_30 + data.buffer[entryCount - 1];
        {
            s32 shift = lc_group_impact(temp_s0_459);
            temp_s6_230 += shift;
            temp_s0_459 += shift;
            spAC += shift;
            spB4 += shift;
        }
        if (temp_s3_301 != 0) {
            if (lc_group_primary())
                battle_command_insert_1_payload_word(0x3E, temp_s0_459, sourceWords, spBF);
            if (func_0020BFE4() != 0) {
                battle_command_insert_4_payload_words(0x17, temp_s0_459, 0, 0x5D, (s32)spBF,
                                                      battle_roster_find_actor_index(sourceWords),
                                                      (*attack_target(sourceWords)));
            }
            if (temp_s0_459 < spAC) {
                spAC = temp_s0_459;
            }
            if (func_0020BFE4() != 0) {
                var_v1_491 = 0x19;
            } else {
                var_v1_491 = 5;
            }
            var_a1_496 = var_v1_491 + temp_s0_459;
            if (spB4 < var_a1_496) {
                spB4 = var_a1_496;
            }
        } else if (battle_art_get_class_response_byte(temp_v0_169->primary_class_id.word,
                                                      temp_v0_169->secondary_class_id.word) &
                   0xFF) {
            if (battle_actor_is_side_one(temp_v0_169) != 0) {
                var_s1_507 = 0x60;
            } else {
                var_s1_507 = 0x5F;
            }
            if (func_0020BFE4() != 0) {
                battle_command_insert_4_payload_words(0x17, temp_s0_459, 0, var_s1_507, (s32)spBF,
                                                      battle_roster_find_actor_index(sourceWords),
                                                      (*attack_target(sourceWords)));
            }
            if (temp_s0_459 < spAC) {
                spAC = temp_s0_459;
            }
            missMask = 0xF;
            if (func_0020BFE4() == 0)
                missMask = 0;
            missMask |= 5;
            var_a1_496 = temp_s0_459 + missMask;
            if (spB4 < var_a1_496) {
                spB4 = var_a1_496;
            }
        }
        var_s5_548 = 0;
        if (temp_s3_301 != 0) {
            spDC = battle_actor_roll_luck_advantage(sourceWords, temp_v0_169);
            if (battle_actor_secondary_class_is_one(sourceWords) != 0) {
                index = 0;
                do {
                    if (sourceWords->primary_children[index] != 0) {
                        temp_s0_568 = battle_compute_accuracy_power(sourceWords);
                        temp_s0_575 =
                            battle_compute_hit_chance(sourceWords, temp_v0_169, temp_s0_568,
                                                      battle_compute_evasion_power(temp_v0_169));
                        var_s5_548 += ((s32)func_00022e60() % 100) < (s32)temp_s0_575;
                    }
                    index += 1;
                } while ((u32)index < 3U);
                spE4 = battle_compute_attack_amount(
                    sourceWords, temp_v0_169,
                    (f32)(s32)((f32)battle_compute_physical_attack_power(sourceWords, temp_v0_169) *
                               g_melee_power_factors[var_s5_548]),
                    0, 0, 0);
            } else {
                spE4 = battle_resolve_single_attack_amount(sourceWords, temp_v0_169, 0, 0, 0);
            }
            temp_s7_636 = battle_evaluate_playback_length(
                &((ChildView *)temp_v0_169->primary_children[0])->record, 0x11, 0);
            for (index = 0; index < entryCount - 1; index++) {
                if (battle_actor_has_flag_1(temp_v0_169) != 0) {
                    battle_command_insert_1_payload_word(
                        0x2D, temp_s6_230 + var_s8_30 + data.buffer[index], temp_v0_169, 0xFFU);
                } else {
                    battle_command_insert_2_payload_words(
                        0x1D, temp_s6_230 + var_s8_30 + data.buffer[index], temp_v0_169, 0xFF,
                        0x11);
                    {
                        s32 nextWord = data.buffer[index + 1];
                        temp_v1_665 = data.buffer[index];
                        if (temp_s7_636 < (nextWord - temp_v1_665)) {
                            battle_command_insert_2_payload_words(
                                0x1D, temp_s6_230 + var_s8_30 + temp_v1_665 + temp_s7_636,
                                temp_v0_169, 0xFF, 0x12);
                        }
                    }
                }
            }
            if (spDC != 0) {
                if (func_0020BFE4() != 0) {
                    battle_command_insert_actor_only(
                        0x33, (temp_s6_230 + var_s8_30 + data.buffer[entryCount - 1]) - 0xA,
                        temp_v0_169);
                }
                battle_command_insert_2_payload_words(
                    0x34, temp_s6_230 + var_s8_30 + data.buffer[entryCount - 1], temp_v0_169, 0xFF,
                    (s32)spBF);
                spE4 *= 2;
            }
            if (spBF == 2) {
                spD7 = battle_find_triggered_class_change(temp_v0_169, 2);
            }
            actionByte = spBF;
            last = &data.buffer[entryCount - 1];
            temp_s3_301 = battle_compute_unblocked_weapon_inflict_mask(sourceWords, temp_v0_169);
            if (spDC != 0) {
                var_v1_742 = battle_actor_can_shift_back_row(temp_v0_169);
            } else {
                var_v1_742 = 0;
            }
            temp_s0_754 = temp_s6_230 + var_s8_30;
            battle_actor_schedule_damage(temp_v0_169, 0, temp_s0_754 + *last, spE4, actionByte,
                                         temp_s3_301 & 0xFF, 1, var_v1_742);
            if ((battle_actor_is_absent_or_has_flag_0(temp_v0_169) != 0) &&
                (battle_actor_is_side_zero(sourceWords) != 0) &&
                (battle_actor_secondary_class_is_one(sourceWords) == 0)) {
                temp_v0_771 = battle_compute_alignment_delta(sourceWords, temp_v0_169);
                if (temp_v0_771 != 0) {
                    (sourceWords->alignment) = (u8)((sourceWords->alignment) + temp_v0_771);
                    battle_command_insert_1_payload_word(0x3F, temp_s0_754 + sp9C, sourceWords,
                                                         temp_v0_771);
                }
            }
            if ((spD7 != 0) && (battle_actor_is_absent_or_has_flag_0(temp_v0_169) == 0) &&
                (battle_actor_has_flag_1(temp_v0_169) == 0)) {
                battle_schedule_and_apply_secondary_class_change(
                    temp_v0_169, temp_s6_230 + var_s8_30 + data.buffer[entryCount - 1], spD7);
                temp_v1_803 = temp_v0_169->scheduled_time;
                if (spB4 < temp_v1_803) {
                    spB4 = temp_v1_803;
                    goto hit_bound_update;
                }
                goto after_bound_update;
            }
        /* Keep the genuine hit and terminal joins separate. The pinned compiler
 * merges their tail after reload allocation; an early goto changes the later
 * spill registers and prevents the publication stores from merging. */
        hit_bound_update:
            temp_v1_895 = temp_v0_169->scheduled_time;
            if (spB4 < temp_v1_895) {
                spB4 = temp_v1_895;
            }
            goto after_bound_update;
        } else {
            temp_s1_815 = battle_art_get_class_response_byte(temp_v0_169->primary_class_id.word,
                                                             temp_v0_169->secondary_class_id.word) &
                          0xFF;
            data.state.copy = ((ChildView *)temp_v0_169->primary_children[0])->record;
            func_001F0E64(&data.state.record, ((0 - (temp_s1_815 == 0)) & 0x17) | 0x15);
            temp_s3_301 = func_001F197C(temp_v0_169, &data.state.evaluator, 0);
            temp_s0_846 = temp_s6_230 + var_s8_30;
            battle_command_insert_1_payload_word(0xE, temp_s0_846 + data.buffer[0], temp_v0_169,
                                                 0xFFU);
            temp_v0_854 = temp_v0_169->primary_children[0];
            temp_s0_856 = temp_s0_846 + data.buffer[entryCount - 1] + temp_s3_301;
            data.state.copy = temp_v0_854->record;
            var_a1_872 = 0x18;
            if (temp_s1_815 != 0) {
                var_a1_872 = 0x16;
            }
            func_001F0E64(&data.state.record, var_a1_872);
            temp_s1_280 = func_001F197C(temp_v0_169, &data.state.evaluator, 0);
            battle_command_insert_1_payload_word(0xF, temp_s0_856, temp_v0_169, 0xFFU);
            temp_s3_301 += temp_s1_280;
            temp_a1_889 = temp_s0_856 + temp_s3_301;
            if (temp_v0_169->scheduled_time < temp_a1_889) {
                temp_v0_169->scheduled_time = temp_a1_889;
            }
        block_149:
            temp_v1_895 = temp_v0_169->scheduled_time;
            if (spB4 < temp_v1_895) {
                spB4 = temp_v1_895;
            }
        }
    after_bound_update:
        if (func_0020BFE4() != 0) {
            spA4 = battle_actor_compute_target_return_time(sourceWords, temp_v0_169, spC7, spCF,
                                                           (s32)sourceWords->world_x,
                                                           (s32)sourceWords->world_z);
            if (lc_group_primary())
                battle_command_insert_2_payload_words(
                    8, temp_s6_230 + var_s8_30 + sp9C, sourceWords, 0xFF,
                    ((sourceWords->secondary_class_id.word) == 0x4A) ? 7 : 0xB);
            if (lc_group_primary())
                battle_command_insert_2_payload_words(9, temp_s6_230 + var_s8_30 + sp9C + spA4,
                                                      sourceWords, 0xFF, 0xC);
        }
        attack_timing(sourceWords)->duration[0] = var_s8_30;
        temp_v1_946 = spB4 - spAC;
        attack_timing(sourceWords)->duration[1] = temp_v1_946;
        temp_v0_951 = (sp9C + spA4) - temp_v1_946;
        attack_timing(sourceWords)->duration[2] = temp_v0_951;
        if (temp_v0_951 < 0) {
            attack_timing(sourceWords)->duration[2] = 0;
        }
        var_v0_63 = 1;
        (sourceWords->scheduled_time) = (s32)(temp_s6_230 + var_s8_30 + sp9C + spA4);
        var_a0_58 = temp_s6_230 + attack_timing(sourceWords)->duration[0] +
                    attack_timing(sourceWords)->duration[1];
    }
    *outputWord = var_a0_58;
    return 1;
}
