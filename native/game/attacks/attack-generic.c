#include "battle-state.h"
#include "game/battle_position_lookup.h"
#include "game/battle_child_sprite.h"
/* Adapted from accepted func_0022D14C.c, SHA256 6dafac5958439ae40985f6f248bb93656d3b4e72e42597078efc349859e90ab3.
 * The original source remains unchanged. */

typedef struct {
    u8 action, class_id, flags, delay;
} AttackPoseRule;
extern const AttackPoseRule *g_attack_pose_rules;
u8 class_get_movement_type(s32, s32);
s32 class_get_row_attack_id(s32, s32, s32);
s32 battle_attack_id_to_effect_id(u8);
u8 battle_effect_id_to_attack_id(u32);
int battle_art_get_action_pose_selector(s32, s32, s32, s32);
s32 battle_formation_row_to_world_x(s32);
s32 func_0020BFE4(void);
s32 battle_actor_primary_class_is_135_136_or_161(void *);
void *battle_roster_lookup_actor(unsigned int index);
u8 battle_formation_row_to_rank(s32);
s32 battle_roster_find_actor_index(void *);
void battle_command_insert_actor_only(s32, s32, void *);
void battle_command_insert_1_payload_word(s32, s32, void *, s32);
void battle_command_insert_2_payload_words(s32, s32, void *, s32, s32);
void battle_command_insert_3_payload_words(s32, s32, void *, s32, s32, s32);
void battle_command_insert_4_payload_words(s32, s32, void *, s32, s32, s32, s32);
void lc_attack_result_event(s32, s32, void *, s32, s32, s32, s32, s32, s32);
void func_0021D7CC(void *);
s32 battle_write_back_and_query_result_flags(void);
s32 battle_evaluate_playback_length(void *, s32, s32 *);
void func_0022A7B8(void *, s32, s32, s32, s32, s32);
void func_0022B06C(void *, u8 *);
int battle_compute_alignment_delta(BattleRosterRecord *, BattleRosterRecord *);

int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
void battle_target_to_formation_pos(s32, s32 *, s32 *);
#include "common/bcopy.h"
int rand(void);

int lc_behavior(int);
int lc_animation_id(int);
void lc_attack_spell_begin(void *);
void lc_attack_record(void *, void *, int, int, int, int);
void lc_attack_finish(void *, int);
int lc_attack_status(void *, int, int);
int lc_attack_visual_program(int, int);
void lc_attack_target_begin(void *);
int lc_attack_name_token(void *, int);

void lc_attack_expand_packet(void *);
void lc_attack_spell_visual_targets(int, int *, int *);
s32 lc_attack_generic(BattleRosterRecord *source, s32 *arg1) {
    s32 lc_before;
    struct {
        AttackPacket packet;
        s32 buffer[6];
        BattleRosterRecord *excluded[20];
    } prefix;
    struct {
        s32 x0, y0, x1, y1;
        u8 value;
    } coords;
    s32 pair[2];
    s32 ids[20];
    s32 effects[20];
    s32 emitCode;
    s32 emitExtra;

    s32 *sp15C;
    s32 sp164;
    s32 sp16C;
    s32 sp174;
    s32 sp17C;
    s32 sp184;
    s32 sp18C;
    s32 sp194;
    s32 sp19C;
    s32 sp1A4;
    s32 sp1AC;
    u8 sp1B7;
    u32 sp1BC;
    u8 sp1C7;
    s32 excluded_count;
    u8 sp1D7;
    s32 retained_count;
    s32 sp1E4;
    s32 sp1F4;
    s32 var_a0_316;
    s32 var_a3_1183;
    s16 temp_v0_1467;
    s32 *temp_v0_1684;
    s32 *var_a0_1664;
    s32 *var_a0_733;
    s32 *var_a1_735;
    s32 *var_s0_427;
    s32 *var_s4_100;
    u8 *var_s7_99;
    s32 *var_v1_1666;
    s32 temp_a0_172;
    s32 temp_a0_350;
    s32 temp_a0_413;
    s32 temp_a0_429;
    s32 temp_a0_616;
    u32 temp_a1_915;
    s32 temp_a2_513;
    s32 temp_s0_1586;
    s32 temp_s0_1700;
    u32 temp_s0_1806;
    s32 temp_s0_523;
    u32 temp_s0_658;
    u32 temp_s0_777;
    u32 temp_s0_866;
    u32 temp_s1_1808;
    s32 temp_s1_1826;
    u32 temp_s1_660;
    u32 temp_s1_779;
    u32 temp_s1_868;
    u32 temp_s1_911;
    u32 temp_s4_913;
    s32 temp_s7_700;
    s32 temp_v0_1085;
    s32 temp_v0_1409;
    s32 temp_v0_1568;
    s32 temp_v0_1607;
    s32 temp_v0_1776;
    s32 temp_v0_1779;
    s32 temp_v0_300;
    s32 temp_v0_307;
    s32 temp_v0_319;
    s32 temp_v0_374;
    s32 temp_v1_1544;
    s32 temp_v1_1746;
    s32 temp_v1_1762;
    s32 temp_v1_1834;
    s32 temp_v1_299;
    s32 temp_v1_306;
    s32 temp_v1_321;
    s32 temp_v1_415;
    s32 temp_v1_418;
    s32 temp_v1_444;
    s32 temp_v1_674;
    u8 temp_v1_974;
    s32 var_a0_990;
    s32 var_a1_1205;
    s32 var_a1_536;
    s32 var_a1_676;
    s32 var_a1_992;
    s32 var_a2_1641;
    s32 var_a3_540;
    s32 var_s0_308;
    s32 var_s0_965;
    s32 var_s1_1474;
    s32 rule_index;
    s32 var_s1_301;

    s32 target_index;
    s32 slot;
    s32 var_v0_323;
    s32 var_v1_171;
    s32 var_v1_457;
    s32 var_s1_844;
    s32 var_s2_802;
    u32 temp_hi_788;
    u32 temp_s8_775;
    u32 temp_v0_804;
    u32 var_a1_182;
    u32 var_a1_468;
    u8 *var_a1_1663;
    u8 *var_s8_98;
    u8 temp_s0_234;
    u8 temp_s0_504;
    u32 temp_v0_1142;
    u8 temp_v0_233;
    s32 temp_v0_44;
    u8 var_a3_492;
    const AttackPoseRule *rule;
    BattleRosterRecord *temp_a2_668;
    void *temp_s0_635;
    BattleRosterRecord *temp_v0_104;
    BattleRosterRecord *temp_v0_1476;
    void *var_a2_537;
    BattleRosterRecord *target;
    BattleRosterRecord *var_v0_433;
    lc_attack_spell_begin(source);
    sp15C = arg1;
    sp17C = 0;
    sp19C = 0;
    sp1A4 = 0;
    sp1B7 = 0;
    sp1BC = 0;
    bzero(&prefix.buffer[0], 0x18);
    sp164 = battle_attack_id_to_effect_id((u8)source->action_id) & 0xFF;
    excluded_count = 0;
    sp1D7 = 0;
    lc_attack_expanded_targets(&prefix.packet, (u8)source->action_id, source);
    if (lc_rules(source)->status != 255 && prefix.packet.header[4] == 8)
        prefix.packet.header[4] = 0;
    if (lc_rules(source)->after != 255 && prefix.packet.header[4] == 11)
        prefix.packet.header[4] = 0;
    temp_v0_44 = lc_attack_records[source->action_id].element;
    sp1C7 = temp_v0_44;
    target = 0;
    sp194 = 0;
    sp18C = 0;
    sp184 = 0;
    sp1AC = 0;
    if ((u32)(temp_v0_44 - 9) < 6U) {
        switch (sp1C7) {
        case 11:
            sp1C7 = 3;
            break;
        case 12:
            sp1C7 = 4;
            break;
        case 9:
        case 13:
            sp1C7 = 1;
            break;
        case 10:
        default:
            sp1C7 = 2;
            break;
        }
    } else if (sp1C7 == 8) {
        sp1C7 = (u8)battle_actor_resolve_equipment_element(source);
    }
    if (lc_behavior(source->action_id) == 0x29) {
        retained_count = 0;
        excluded_count = 0;
        target_index = 0;
        while (target_index < prefix.packet.count) {
            temp_v0_104 = battle_roster_lookup_actor(prefix.packet.ids[target_index]);
            if ((battle_actor_has_flag_1(temp_v0_104) != 0) ||
                (battle_actor_has_flag_3(temp_v0_104) != 0) ||
                (battle_actor_has_flag_2(temp_v0_104) != 0) ||
                ((class_get_movement_type((temp_v0_104->primary_class_id.bytes.low),
                                          (temp_v0_104->secondary_class_id.bytes.low)) &
                  0xFF) != 1)) {
                prefix.packet.ids[retained_count] = prefix.packet.ids[target_index];
                prefix.packet.halfwords[retained_count] = prefix.packet.halfwords[target_index];
                prefix.packet.bytes[retained_count] = prefix.packet.bytes[target_index];
                retained_count += 1;
            } else {
                {
                    prefix.excluded[excluded_count] = temp_v0_104;
                }
                excluded_count += 1;
            }
            target_index += 1;
        }
        prefix.packet.count = retained_count;
    }
    if (prefix.packet.count == 0) {
        if (lc_behavior(source->action_id) != 0x29) {
            var_v1_171 = (source->scheduled_time);
            temp_a0_172 = *sp15C;
            if (var_v1_171 < temp_a0_172) {
                var_v1_171 = temp_a0_172;
            }
            {
                u32 emptyGlobalBound;
                (source->scheduled_time) = var_v1_171;
                emptyGlobalBound = attack_schedule()->minimum_time;
                var_a1_182 =
                    emptyGlobalBound < (u32)var_v1_171 ? (u32)var_v1_171 : emptyGlobalBound;
            }
            (source->scheduled_time) = (s32)var_a1_182;
            battle_command_insert_actor_only(0x1C, (s32)var_a1_182, source);
            (source->actions_used) = (s32)((source->actions_used) + 1);
            *sp15C = (source->scheduled_time);
            lc_attack_finish(source, *sp15C);
            return 0;
        }
        goto block_32;
    }
block_32:
    lc_attack_calculate(&prefix.packet, source, (BattleRosterRecord *)0, (BattleRosterRecord *)0);
    if (func_0020BFE4() != 0) {
        if ((u32)((source->action_kind) - 4) < 2U) {
            const AttackPoseRule *rules = g_attack_pose_rules;
            prefix.buffer[0] = 0;
            sp1B7 = 0;
            sp17C = 0;
            if (rules->action != 0) {
                rule_index = 0;
                do {
                    rule = &rules[rule_index];
                    if ((rule->action == lc_animation_id(source->action_id)) &&
                        (rule->class_id == (source->secondary_class_id.word))) {
                        temp_v0_233 = rule->flags;
                        temp_s0_234 = temp_v0_233 & 0x3F;
                        sp1B7 = temp_s0_234;
                        if ((temp_v0_233 & 0x80) &&
                            (battle_formation_compare_columns_by_side(
                                 source, battle_roster_lookup_actor(prefix.packet.ids[0])) == 0)) {
                            sp1B7 = temp_s0_234 + 1;
                        }
                        if ((g_attack_pose_rules[rule_index].flags & 0x40) &&
                            (battle_formation_compare_columns_by_side(
                                 source, battle_roster_lookup_actor(prefix.packet.ids[0])) != 0)) {
                            sp1B7 += 1;
                        }
                        sp17C = battle_evaluate_playback_length(
                            &((ChildView *)source->primary_children[0])->record, sp1B7, 0);
                        prefix.buffer[0] = (s32)g_attack_pose_rules[rule_index].delay;
                    }
                    ++rule_index;
                    rules = g_attack_pose_rules;
                } while (rules[rule_index].action != 0);
            }
            if (sp1B7 == 0) {
                sp1B7 = battle_art_get_action_pose_selector(
                    (source->primary_class_id.word), (source->secondary_class_id.word),
                    class_get_row_attack_id((source->primary_class_id.bytes.low),
                                            (source->secondary_class_id.bytes.low),
                                            battle_formation_row_to_rank((source->formation_row)) &
                                                0xFF) &
                        0xFF,
                    0);
                sp17C = battle_evaluate_playback_length(
                    &((ChildView *)source->primary_children[0])->record, sp1B7, &prefix.buffer[0]);
            }
        }
        if ((source->action_kind) == 5) {
            if (battle_actor_primary_class_is_135_136_or_161(source) == 0) {
                target = battle_roster_lookup_actor(prefix.packet.ids[0]);
                temp_v1_299 = (s32)target->world_x;
                temp_v0_300 = (s32)source->world_x;
                var_s1_301 = temp_v1_299 - temp_v0_300;
                if (var_s1_301 <= 0) {
                    var_s1_301 = temp_v0_300 - temp_v1_299;
                }
                temp_v1_306 = (s32)target->world_z;
                temp_v0_307 = (s32)source->world_z;
                var_s0_308 = temp_v1_306 - temp_v0_307;
                if (var_s0_308 <= 0) {
                    var_s0_308 = temp_v0_307 - temp_v1_306;
                }
                sp19C =
                    battle_formation_row_to_world_x(battle_actor_is_side_zero(source) != 0 ? 5 : 3);
                temp_v1_321 = (s32)source->world_x;
                var_v0_323 = sp19C - temp_v1_321;
                /* The real divide/store tails merge after reload in GCC 2.7.2.
                 * Their join keeps the predicate loads out of the divide block
                 * and preserves the required quotient reload in both Y arms. */
                if (var_v0_323 > 0) {
                    sp1A4 = (s32)(var_s0_308 * var_v0_323) / var_s1_301;
                } else {
                    var_v0_323 = temp_v1_321 - sp19C;
                    sp1A4 = (s32)(var_s0_308 * var_v0_323) / var_s1_301;
                }
                temp_a0_350 = (s32)source->world_z;
                if ((target->formation_column) < (source->formation_column)) {
                    sp1A4 = temp_a0_350 - sp1A4;
                } else {
                    sp1A4 += temp_a0_350;
                }
                sp184 = battle_actor_compute_approach_time(source, (s32)source->world_x,
                                                           (s32)source->world_z, sp19C, sp1A4);
                temp_v0_374 = battle_evaluate_playback_length(
                    &((ChildView *)source->primary_children[0])->record, 6U, 0);
                sp18C = temp_v0_374;
                sp184 += temp_v0_374;
            } else {
                goto block_65;
            }
        } else {
        block_65:
            if ((source->action_kind) == 3) {
                sp1B7 = battle_art_get_action_pose_selector(
                    (source->primary_class_id.word), (source->secondary_class_id.word),
                    class_get_row_attack_id((source->primary_class_id.bytes.low),
                                            (source->secondary_class_id.bytes.low),
                                            battle_formation_row_to_rank((source->formation_row)) &
                                                0xFF) &
                        0xFF,
                    0);
                sp17C = battle_evaluate_playback_length(
                    &((ChildView *)source->primary_children[0])->record, sp1B7, &prefix.buffer[0]);
            }
        }
    } else {
        prefix.buffer[0] = 5;
        sp184 = 0;
    }
    temp_a0_413 = (source->scheduled_time);
    temp_v1_415 = *sp15C - (prefix.buffer[0] + sp184);
    temp_v1_418 = temp_v1_415 & ((s32)~temp_v1_415 >> 0x1F);
    sp16C = temp_v1_418;
    if (temp_v1_418 < temp_a0_413) {
        sp16C = temp_a0_413;
    }
    target_index = 0;
    if (target_index < prefix.packet.count) {
        var_s0_427 = prefix.packet.ids;
        do {
            temp_a0_429 = *var_s0_427;
            if (temp_a0_429 < 0x14) {
                var_v0_433 = battle_roster_lookup_actor(temp_a0_429);
            } else {
                battle_target_to_formation_pos(temp_a0_429, &coords.x0, &coords.y0);
                var_v0_433 = battle_roster_find_actor_at_position(coords.x0, coords.y0);
            }
            temp_v1_444 = (var_v0_433->scheduled_time);
            if (sp16C < temp_v1_444) {
                sp16C = temp_v1_444;
            }
            target_index += 1;
            var_s0_427++;
        } while (target_index < prefix.packet.count);
    }
    var_v1_457 = (source->scheduled_time);
    if (var_v1_457 < sp16C) {
        var_v1_457 = sp16C;
    }
    {
        u32 globalBound;
        (source->scheduled_time) = var_v1_457;
        globalBound = attack_schedule()->minimum_time;
        var_a1_468 = globalBound < (u32)var_v1_457 ? (u32)var_v1_457 : globalBound;
    }
    (source->scheduled_time) = (s32)var_a1_468;
    battle_command_insert_actor_only(0x1C, (s32)var_a1_468, source);
    sp16C = (source->scheduled_time);
    sp174 = sp16C;
    (source->actions_used) = (s32)((source->actions_used) + 1);
    if ((source->secondary_class_id.word) == 0xA4) {
        battle_command_insert_1_payload_word(0x3E, sp16C, source, 8);
    } else {
        battle_command_insert_1_payload_word(0x3E, sp16C, source, sp1C7);
    }
    if (func_0020BFE4() != 0) {
        s32 normalEmitCode;
        temp_s0_504 = (source->action_kind);
        if (temp_s0_504 == 5) {
            /* Keep this local result separate across the real lookup call;
             * folding it into the persistent value changes retail registers. */
            s32 type5SumValue = sp16C + sp184;
            temp_a2_513 = battle_formation_row_to_rank((source->formation_row)) & 0xFF;
            sp174 = type5SumValue;
            temp_s0_523 =
                class_get_row_attack_id((source->primary_class_id.bytes.low),
                                        (source->secondary_class_id.bytes.low), temp_a2_513);
            battle_command_insert_3_payload_words(4, sp16C, source, 0xFF, prefix.packet.ids[0],
                                                  (s32)temp_s0_504);
            battle_command_insert_2_payload_words(5, sp174 - sp18C, source, 0xFF, 6);
            battle_command_insert_4_payload_words(0xB, sp174, source, 0xFF, temp_s0_523 & 0xFF,
                                                  lc_attack_name_token(source, sp164), sp1B7);
            goto event_b_done;
        }
        normalEmitCode =
            class_get_row_attack_id((source->primary_class_id.bytes.low),
                                    (source->secondary_class_id.bytes.low),
                                    battle_formation_row_to_rank((source->formation_row)) & 0xFF) &
            0xFF;
        emitExtra = sp1B7;
        battle_command_insert_4_payload_words(0xB, sp16C, source, 0xFF, normalEmitCode,
                                              lc_attack_name_token(source, sp164), emitExtra);
        if ((source->primary_class_id.word) == 0x87) {
            battle_command_insert_4_payload_words(0xB, sp16C, source + 1, 0xFF, normalEmitCode,
                                                  lc_attack_name_token(source, sp164), emitExtra);
        }
    } else {
        emitCode = class_get_row_attack_id(
                       (source->primary_class_id.bytes.low), (source->secondary_class_id.bytes.low),
                       battle_formation_row_to_rank((source->formation_row)) & 0xFF) &
                   0xFF;
        battle_command_insert_4_payload_words(0xB, sp16C, source, 0, emitCode,
                                              lc_attack_name_token(source, sp164), 0);
        if ((source->primary_class_id.word) == 0x87) {
            battle_command_insert_4_payload_words(0xB, sp16C, source + 1, 0, emitCode,
                                                  lc_attack_name_token(source, sp164), 0);
        }
    }
event_b_done:
    ++stream_tail()->group;
    temp_a0_616 = (*attack_target(source));
    sp16C += 1;
    if (temp_a0_616 >= 0x2F) {
        sp1D7 = 1;
    } else if (temp_a0_616 >= 0x14) {
        battle_target_to_formation_pos(temp_a0_616, &coords.x1, &coords.y1);
        temp_s0_635 = battle_roster_find_actor_at_position(coords.x1, coords.y1);
        if (battle_roster_lookup_actor(prefix.packet.ids[0]) != temp_s0_635) {
            sp1D7 = 1;
        }
    }
    if (func_0020BFE4() != 0) {
        s32 excludedTimeBase;
        target_index = 0;
        if (target_index < excluded_count) {
            excludedTimeBase = sp16C + sp184;
            do {
                temp_s0_658 = rand();
                temp_s1_660 = rand();
                {
                    u32 thirdRandom = rand();
                    temp_s0_658 <<= 0x12;
                    temp_s0_658 &= 0x0C000000;
                    temp_s1_660 <<= 0xF;
                    temp_s0_658 |= temp_s1_660;
                    temp_s0_658 |= thirdRandom;
                }
                var_a1_676 = excludedTimeBase + prefix.buffer[0] + (temp_s0_658 % 3);
                temp_a2_668 = prefix.excluded[target_index];
                temp_v1_674 = temp_a2_668->scheduled_time;
                if (var_a1_676 < temp_v1_674) {
                    var_a1_676 = temp_v1_674;
                }
                battle_command_insert_1_payload_word(0x2E, var_a1_676, temp_a2_668, 0xFFU);
                target_index += 1;
            } while (target_index < excluded_count);
        }
    }
    target_index = 0;
    if (target_index < prefix.packet.count) {
        temp_s7_700 = sp16C + sp184;
        sp1F4 = (s32)sp1C7;
        do {
            sp1E4 = 0;
            target = battle_roster_lookup_actor(prefix.packet.ids[target_index]);
            if (target == 0 || battle_actor_is_absent_or_has_flag_0(target) != 0) {
                for (slot = target_index; slot < prefix.packet.count - 1; ++slot) {
                    int next = slot + 1;
                    prefix.packet.ids[slot] = prefix.packet.ids[next];
                    prefix.packet.halfwords[slot] = prefix.packet.halfwords[next];
                    prefix.packet.bytes[slot] = prefix.packet.bytes[next];
                    prefix.packet.values[slot] = prefix.packet.values[next];
                }
                target_index -= 1;
                prefix.packet.count -= 1;
            } else {
                    u32 mixedRandomWord;
                    s32 helperResult363 = battle_compute_evasion_power(target);
                    lc_before = target->hp;
                    lc_attack_target_begin(target);
                    temp_s8_775 = battle_compute_hit_chance(
                        source, target, prefix.packet.halfwords[target_index], helperResult363);
                    temp_s0_777 = rand();
                    temp_s1_779 = rand();
                    mixedRandomWord =
                        ((temp_s0_777 << 0x12) & 0x0C000000) | (temp_s1_779 << 0xF) | rand();
                    sp1BC = (u32)prefix.packet.values[target_index];
                    var_s2_802 = temp_s8_775 > (mixedRandomWord % 100U);
                    if (prefix.packet.header[2] == 4) {
                        temp_v0_804 = (u16)target->hp >> 1;
                        sp1BC = temp_v0_804;
                        if (temp_v0_804 == 0) {
                            sp1BC = 1;
                        }
                        if ((s32)sp1BC >= 0x2710) {
                            sp1BC = 0x270F;
                        }
                    }
                    if (prefix.packet.header[3] == 9) {
                        sp1BC &= 0 - (battle_actor_secondary_class_is_45_to_48(target) == 0);
                    } else if (prefix.packet.header[3] == 3) {
                        var_s2_802 = battle_actor_has_equipment_category_14_or_15(target) == 0;
                    }
                    if (var_s2_802 != 0) {
                        var_s2_802 =
                            battle_effect_passes_protection_check(prefix.packet.header[1], target);
                    }
                    var_s1_844 = 0;
                    coords.value = 0;
                    if (prefix.packet.header[4] == 8) {
                        coords.value = prefix.packet.header[5];
                        switch (prefix.packet.header[7]) {
                        case 4:
                            if (var_s2_802 != 0) {
                                u32 halfMixedRandomWord;
                                temp_s0_866 = rand();
                                temp_s1_868 = rand();
                                halfMixedRandomWord = ((temp_s0_866 << 0x12) & 0x0C000000) |
                                                      (temp_s1_868 << 0xF) | rand();
                                var_s1_844 = (s32)temp_s8_775 / 2;
                                if ((halfMixedRandomWord % 100U) < (u32)var_s1_844) {
                                    var_s1_844 = 1;
                                } else {
                                    var_s1_844 = 0;
                                }
                            }
                            break;
                        case 5:
                            var_s1_844 = var_s2_802;
                            break;
                        case 6:
                            if ((var_s2_802 != 0) && ((s32)sp1BC >= (s32)target->hp)) {
                            case 2:
                                var_s1_844 = 1;
                            }
                            break;
                        case 11:
                            if (var_s2_802 != 0) {
                                temp_s1_911 = rand();
                                temp_s4_913 = rand();
                                temp_a1_915 = rand();
                                var_s1_844 = (s32)temp_s8_775 / 4;
                                var_s1_844 = (u32)((((temp_s1_911 << 0x12) & 0x0C000000) |
                                                    (temp_s4_913 << 0xF) | temp_a1_915) %
                                                   100) < var_s1_844;
                            }
                            break;
                        }
                        if (var_s1_844 != 0) {
                            var_s1_844 =
                                battle_effect_passes_protection_check(coords.value, target);
                        }
                    }
                    {
                        u8 *publicationByte = prefix.packet.secondary;
                        publicationByte += target_index;
                        *publicationByte = var_s1_844;
                    }
                    {
                        if (prefix.packet.header[1] == 5 || prefix.packet.header[1] == 6 ||
                            prefix.packet.header[1] == 11 || prefix.packet.header[1] == 16) {
                            s32 hitTime = temp_s7_700 + prefix.buffer[0];
                            if (var_s2_802) {
                                if (!lc_attack_status(target, prefix.packet.header[1], hitTime)) {
                                    lc_attack_result_event(0x1F, hitTime, target, 5, 0, 0, sp1F4,
                                                           (s32)stream_tail()->group, 0);
                                }
                            } else if (prefix.packet.header[1] == 6 ||
                                       prefix.packet.header[1] == 16) {
                                if ((battle_actor_has_flag_1(target) != 0) ||
                                    (battle_actor_has_flag_3(target) != 0) ||
                                    (battle_actor_has_flag_2(target) != 0)) {
                                    lc_attack_result_event(0x1F, hitTime, target, 0xF, 0, 0, sp1F4,
                                                           (s32)stream_tail()->group, 0xD);
                                } else {
                                    lc_attack_result_event(0x1F, hitTime, target, 6, 0, 0, sp1F4,
                                                           (s32)stream_tail()->group, 0);
                                }
                            } else {
                                lc_attack_result_event(0x1F, hitTime, target, 5, 0, 0, sp1F4,
                                                       (s32)stream_tail()->group, 0);
                            }
                            target->scheduled_time = hitTime;
                            goto mode_done;
                        }
                        if (prefix.packet.header[1] == 1) {
                            /* Keep the time store in each real hit arm. The pinned
                         * compiler retains their join during scheduling, then
                         * merges the tails; hoisting the store changes the call
                         * delay slot. */
                            if (var_s2_802 != 0) {
                                func_0022A7B8(target, 0, temp_s7_700 + prefix.buffer[0], sp1BC,
                                              sp1F4, 0);
                                var_s0_965 = -1;
                                temp_v1_974 =
                                    lc_attack_records[battle_effect_id_to_attack_id((u8)sp164)]
                                        .element &
                                    0xFF;
                                if (coords.value == 3) {
                                    var_s0_965 = 0;
                                } else {
                                    if (temp_v1_974 == 10) {
                                        var_s0_965 = 1;
                                    } else if (temp_v1_974 == 2) {
                                        var_s0_965 = 2;
                                    }
                                }
                                if (var_s0_965 != -1) {
                                    var_a1_992 = 0;
                                    for (var_a0_990 = target_index;
                                         var_a0_990 < prefix.packet.count; ++var_a0_990)
                                        var_a1_992 += prefix.packet.ids[target_index] ==
                                                      prefix.packet.ids[var_a0_990];
                                    if ((var_a1_992 ^ 1) == 0) {
                                        sp1E4 =
                                            battle_find_triggered_class_change(target, var_s0_965);
                                    }
                                }
                                if ((sp1E4 != 0) &&
                                    (battle_actor_is_absent_or_has_flag_0(target) == 0) &&
                                    (battle_actor_has_flag_1(target) == 0)) {
                                    lc_attack_result_event(
                                        0x1F, temp_s7_700 + prefix.buffer[0], target, 0xD,
                                        (s32)sp1BC >> 8, (s32)((u8)sp1BC), sp1F4,
                                        (s32)stream_tail()->group, (s32)((u8)sp1E4));
                                    battle_roster_change_actor_secondary_class(target, sp1E4);
                                } else {
                                    if (var_s1_844 != 0) {
                                        func_0022B06C(target, &coords.value);
                                    }
                                    lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0],
                                                           target, 0, (s32)sp1BC >> 8, ((u8)sp1BC),
                                                           sp1F4, (s32)stream_tail()->group,
                                                           var_s1_844 ? coords.value : 0);
                                }
                                target->scheduled_time = temp_s7_700 + prefix.buffer[0];
                            } else {
                                temp_v0_1085 = (s32)sp1BC / 2;
                                sp1BC = temp_v0_1085;
                                if (temp_v0_1085 <= 0) {
                                    sp1BC = 1;
                                }
                                if ((s32)sp1BC >= 0x2710) {
                                    sp1BC = 0x270F;
                                }
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       1, (s32)sp1BC >> 8, (s32)((u8)sp1BC), sp1F4,
                                                       (s32)stream_tail()->group, 0);
                                func_0022A7B8(target, 0, temp_s7_700 + prefix.buffer[0], sp1BC,
                                              sp1F4, 0);
                                target->scheduled_time = temp_s7_700 + prefix.buffer[0];
                            }
                            if ((battle_actor_is_absent_or_has_flag_0(target) != 0) &&
                                (battle_actor_is_side_zero(source) != 0) &&
                                (battle_actor_secondary_class_is_one(source) == 0)) {
                                temp_v0_1142 = battle_compute_alignment_delta(source, target);
                                if (temp_v0_1142 != 0) {
                                    source->alignment = (u8)(source->alignment + temp_v0_1142);
                                    battle_command_insert_1_payload_word(0x3F, sp174, source,
                                                                         temp_v0_1142);
                                }
                            }
                            goto mode_done;
                        } else if (prefix.packet.header[1] == 2) {
                            target->hp =
                                (u16)(target->hp + battle_actor_limit_hp_gain(target, sp1BC));
                            func_0022B06C(target, &coords.value);
                            lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target, 2,
                                                   (s32)sp1BC >> 8, ((u8)sp1BC), sp1F4,
                                                   (s32)stream_tail()->group, coords.value);
                            target->scheduled_time = temp_s7_700 + prefix.buffer[0];
                            goto mode_done;

                        } else if (prefix.packet.header[1] == 8) {
                            if (var_s2_802 != 0) {
                                target->battle_flags = (s32)(target->battle_flags | 8);
                                if (var_s1_844 != 0) {
                                    func_0022B06C(target, &coords.value);
                                }
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       3, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       var_s1_844 ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target) != 0) ||
                                       (battle_actor_has_flag_3(target) != 0) ||
                                       (battle_actor_has_flag_2(target) != 0)) {
                                /* Retain the real buffer copy before reusing the scalar
                             * for argument nine; this preserves local allocation. */
                                s32 mode8Extra = prefix.buffer[0];
                                s32 mode8Buffer = mode8Extra;
                                mode8Extra = 0xD;
                                lc_attack_result_event(0x1F, temp_s7_700 + mode8Buffer, target, 0xF,
                                                       0, 0, sp1F4, (s32)stream_tail()->group,
                                                       mode8Extra);
                            } else {
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       6, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       0);
                            }
                            target->scheduled_time = temp_s7_700 + prefix.buffer[0];
                            goto mode_done;

                        } else if (prefix.packet.header[1] == 10) {
                            if (var_s2_802 != 0) {
                                target->battle_flags = (s32)(target->battle_flags | 0x10);
                                func_0021D7CC(target);
                                if (var_s1_844 != 0) {
                                    func_0022B06C(target, &coords.value);
                                }
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       7, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       var_s1_844 ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target) != 0) ||
                                       (battle_actor_has_flag_3(target) != 0) ||
                                       (battle_actor_has_flag_2(target) != 0)) {
                                /* Same real buffer/extra phases as the mode8 arm. */
                                s32 mode10Extra = prefix.buffer[0];
                                s32 mode10Buffer = mode10Extra;
                                mode10Extra = 0xD;
                                lc_attack_result_event(0x1F, temp_s7_700 + mode10Buffer, target,
                                                       0xF, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       mode10Extra);
                            } else {
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       6, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       0);
                            }
                            target->scheduled_time = temp_s7_700 + prefix.buffer[0];
                            goto mode_done;

                        } else if (prefix.packet.header[1] == 4) {
                            if (var_s2_802 != 0) {
                                target->battle_flags = (s32)(target->battle_flags | 4);
                                if (var_s1_844 != 0) {
                                    func_0022B06C(target, &coords.value);
                                }
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       4, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       var_s1_844 ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target) != 0) ||
                                       (battle_actor_has_flag_3(target) != 0) ||
                                       (battle_actor_has_flag_2(target) != 0)) {
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       0xF, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       0xD);
                            } else {
                                /* Keep each default call in its real mode arm. Sharing the call
                             * in C changes later scratch-register choices in GCC 2.7.2. */
                                lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0], target,
                                                       6, 0, 0, sp1F4, (s32)stream_tail()->group,
                                                       coords.value);
                            }
                            target->scheduled_time = temp_s7_700 + prefix.buffer[0];
                            goto mode_done;

                        } else if (prefix.packet.header[1] == 3) {
                            if (var_s2_802 != 0) {
                                temp_v0_1409 = battle_find_triggered_class_change(target, 0);
                                sp1E4 = temp_v0_1409;
                                if (temp_v0_1409 != 0) {
                                    lc_attack_result_event(
                                        0x1F, temp_s7_700 + prefix.buffer[0], target, 0xE, 0, 0,
                                        sp1F4, (s32)stream_tail()->group, (s32)((u8)sp1E4));
                                    battle_roster_change_actor_secondary_class(target, sp1E4);
                                } else {
                                    target->battle_flags = (s32)(target->battle_flags | 2);
                                    if (var_s1_844 != 0) {
                                        func_0022B06C(target, &coords.value);
                                    }
                                    lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0],
                                                           target, 0xB, 0, 0, sp1F4,
                                                           (s32)stream_tail()->group,
                                                           var_s1_844 ? coords.value : 0);
                                }
                                target->scheduled_time = (s32)(temp_s7_700 + prefix.buffer[0]);
                                temp_v0_1467 = battle_write_back_and_query_result_flags();
                                scene_tail()->result_flags = temp_v0_1467;
                                var_s1_1474 = 0;
                                if (temp_v0_1467 & 0xFFFF) {
                                loop_241:
                                    temp_v0_1476 = battle_roster_lookup_actor(var_s1_1474);
                                    if (battle_actor_is_absent_or_has_flag_0(temp_v0_1476) == 0) {
                                        temp_v0_1476->actions_used =
                                            (s32)temp_v0_1476->action_limit;
                                    }
                                    var_s1_1474 += 1;
                                    if (var_s1_1474 < 0x14) {
                                        goto loop_241;
                                    }
                                }
                            } else {
                                if ((battle_actor_has_flag_1(target) != 0) ||
                                    (battle_actor_has_flag_3(target) != 0) ||
                                    (battle_actor_has_flag_2(target) != 0)) {
                                    lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0],
                                                           target, 0xF, 0, 0, sp1F4,
                                                           (s32)stream_tail()->group, 0xD);
                                } else {
                                    lc_attack_result_event(0x1F, temp_s7_700 + prefix.buffer[0],
                                                           target, 6, 0, 0, sp1F4,
                                                           (s32)stream_tail()->group, coords.value);
                                }
                                target->scheduled_time = temp_s7_700 + prefix.buffer[0];
                                goto mode_done;
                            }
                            goto mode_done;
                        }
                    }
                    goto mode_done;
                mode_done:;
                    if (lc_attack_scratch.context.repeatVisual &&
                        !lc_attack_scratch.context.resultStarted) {
                        s32 hitTime = temp_s7_700 + prefix.buffer[0];
                        lc_attack_result_event(0x1F, hitTime, target, 5, 0, 0, sp1F4,
                                               (s32)stream_tail()->group, 0);
                        if (target->scheduled_time < hitTime) {
                            target->scheduled_time = hitTime;
                        }
                    }
                    lc_attack_record(source, target, sp1BC, lc_before, var_s2_802,
                                     temp_s7_700 + prefix.buffer[0]);
                    temp_v1_1544 = target->scheduled_time;
                    if (sp1AC < temp_v1_1544) {
                        sp1AC = temp_v1_1544;
                    }
            }
            target_index += 1;
        } while (target_index < prefix.packet.count);
    }

    if (prefix.packet.header[4] == 0xB) {
        if (prefix.packet.header[5] == 1) {
            temp_v0_1568 = battle_resolve_single_attack_amount(source, target, 1, sp1BC, 0);
            sp1BC = temp_v0_1568;
            temp_s0_1586 = sp16C + sp184;
            lc_attack_result_event(0x1F, temp_s0_1586 + prefix.buffer[0], source, 0,
                                   temp_v0_1568 >> 8, (s32)((u8)sp1BC), (s32)sp1C7,
                                   (s32)stream_tail()->group, 0);
            func_0022A7B8(source, 0, temp_s0_1586 + prefix.buffer[0], (u32)sp1BC, (s32)sp1C7, 0);
        } else if (prefix.packet.header[5] == 2) {
            temp_v0_1607 = battle_resolve_single_attack_amount(source, target, 1, sp1BC, 0);
            sp1BC = temp_v0_1607;
            lc_attack_result_event(0x1F, sp16C + sp184 + prefix.buffer[0], source, 2,
                                   temp_v0_1607 >> 8, (s32)((u8)sp1BC), (s32)sp1C7,
                                   (s32)stream_tail()->group, 0);
            source->hp = (u16)(source->hp + battle_actor_limit_hp_gain(source, (u32)sp1BC));
        }
    }
    lc_attack_finish(source, sp16C + sp184 + prefix.buffer[0]);
    pair[0] = battle_roster_find_actor_index(source);
    var_a2_1641 = 0;
    sp16C -= 1;
    if ((prefix.packet.header[8] == 8) || (prefix.packet.header[8] == 9)) {
        goto output_copy;
    }
    if ((prefix.packet.header[8] & 0xFF) == 0xA) {
        goto output_copy;
    }
    if (sp1D7 == 0) {
        goto output_copy;
    }
    ids[0] = (*attack_target(source));
    var_a2_1641 = 1;
    effects[0] = 0;
output_copy:
    for (target_index = 0; target_index < prefix.packet.count; target_index++) {
        ids[var_a2_1641] = prefix.packet.ids[target_index];
        effects[var_a2_1641] = prefix.packet.secondary[target_index];
        var_a2_1641++;
    }
    effects[var_a2_1641] = -1;
    ids[var_a2_1641] = -1;
    pair[1] = -1;
    temp_s0_1700 = sp16C + sp184;
    lc_attack_spell_visual_targets(source->action_id, ids, effects);
    battle_command_insert_4_payload_words(0x16, temp_s0_1700 + prefix.buffer[0], 0,
                                          lc_attack_visual_program(source->action_id, sp164),
                                          (s32)&pair[0], (s32)&ids[0], (s32)&effects[0]);
    if ((func_0020BFE4() != 0) && ((source->action_kind) == 5) &&
        (battle_actor_primary_class_is_135_136_or_161(source) == 0)) {
        sp194 = battle_actor_compute_return_time(source, sp19C, sp1A4, (s32)source->world_x,
                                                 (s32)source->world_z);
        battle_command_insert_3_payload_words(0xA, temp_s0_1700 + sp17C, source, 0xFF, 0xB, sp194);
        sp194 += battle_evaluate_playback_length(
            &((ChildView *)source->primary_children[0])->record, 0xCU, 0);
    }
    temp_v1_1746 = sp16C + sp184 + prefix.buffer[0];
    if (sp1AC < temp_v1_1746) {
        sp1AC = temp_v1_1746;
    }
    attack_timing(source)->duration[0] = (s32)(sp184 + prefix.buffer[0]);
    temp_v1_1762 = ((sp1AC - sp16C) - sp184) - prefix.buffer[0];
    attack_timing(source)->duration[1] = sp17C < temp_v1_1762 ? temp_v1_1762 : sp17C;
    attack_timing(source)->duration[2] = sp194;
    temp_v0_1776 = sp16C + sp184 + prefix.buffer[0] + attack_timing(source)->duration[1];
    (source->scheduled_time) = temp_v0_1776;
    temp_v0_1779 = temp_v0_1776 + 0x200;
    *sp15C = temp_v0_1779;
    (attack_schedule()->minimum_time) = (u32)temp_v0_1779;
    battle_command_insert_1_payload_word(0x20, *sp15C, 0, stream_tail()->group);
    sp16C = *sp15C;
    if (func_0020BFE4() != 0) {
        for (target_index = 0; target_index < excluded_count; target_index++) {
            temp_s0_1806 = rand();
            temp_s1_1808 = rand();
            temp_s1_1826 =
                *sp15C +
                ((((temp_s0_1806 << 0x12) & 0x0C000000) | (temp_s1_1808 << 0xF) | rand()) % 6);
            battle_command_insert_1_payload_word(0x2F, temp_s1_1826, prefix.excluded[target_index],
                                                 0xFFU);
            (prefix.excluded[target_index]->scheduled_time) = temp_s1_1826 + 0xA;
            temp_v1_1834 = (prefix.excluded[target_index]->scheduled_time);
            if (sp16C < temp_v1_1834) {
                sp16C = temp_v1_1834;
            }
        }
    }
    *sp15C = sp16C;
    return 1;
}
