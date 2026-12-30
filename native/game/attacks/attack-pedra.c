#include "battle-state.h"
/* Adapted from accepted func_00232458.c, SHA256 51ebf55f9cd5fb40c6523b3feeef9bb591c6fb342bdcbfdfa95236c2b485f490.
 * The original source remains unchanged. */

/* Observed byte/list offsets: A8, B0, B8 and E8; gap bytes are unconsumed. */
typedef struct DispatchLists {
    u8 modifier;
    u8 unknown01[7];
    int single[2];
    int ids[20];
    int flags[20];
} DispatchLists;

#include "common/bcopy.h"
extern int rand(void);
extern int battle_choose_best_pattern_target(int, int, int, int);
extern int func_0025FD00(u16);
extern void battle_command_insert_without_actor(int, int);
extern void *battle_roster_lookup_actor(unsigned int index);
int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
extern void func_0022A7B8(void *, int, int, int, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
extern void lc_attack_result_event(int, int, void *, int, int, int, int, int, int);
extern void func_0022B06C(void *, u8 *);
extern int battle_roster_find_actor_index(void *);
extern void battle_command_insert_4_payload_words(int, int, void *, int, int, int, int);
extern void battle_command_insert_1_payload_word(int, int, void *, int);

void lc_attack_pedra_begin(void *);
void lc_attack_retarget(void *, int, void *);
void lc_attack_record(void *, void *, int, int, int, int);
void lc_attack_finish(void *, int);
int lc_attack_status(void *, int, int);
int lc_attack_visual_program(int, int);
void lc_attack_target_begin(void *);

void lc_attack_expand_packet(void *);
void lc_attack_spell_visual_targets(int, int *, int *);
int lc_attack_pedra(u8 *input, int *outTime) {
    AttackPacket descriptor;
    DispatchLists lists;
    BattleRosterRecord *temporary_actor;
    BattleRosterRecord *actor;
    BattleRosterRecord *scanObject;
    int i;
    int j;
    int identifierOrNumerator;
    int initialInput2;
    int side;
    int producer;
    int narrowed;
    int time;
    int maximum;
    int threshold;
    int lc_before, lc_calculated;
    int value;
    int primary;
    int secondary;
    int mode;
    int repeated;
    int producerInputOrRepeatLimit;
    int repeatPredicate;
    int special;
    /* The early identifier and later signed quarter numerator have disjoint uses.
       Keeping their real phases in one word preserves the call-crossing constraint. */
    u32 third;
    u32 mainMix;
    u32 mainFirst;
    u32 mainSecond;

    bzero(&descriptor, 0x80);
    descriptor.header[0] = lc_attack_records[input[2]].field_06[0];
    descriptor.header[1] = lc_attack_records[input[2]].field_06[1];
    descriptor.header[2] = lc_attack_records[input[2]].field_06[2];
    descriptor.header[3] = lc_attack_records[input[2]].field_06[3];
    descriptor.header[4] = lc_attack_records[input[2]].field_06[4];
    descriptor.header[5] = lc_attack_records[input[2]].field_06[5];
    descriptor.header[6] = lc_attack_records[input[2]].field_06[6];
    descriptor.header[7] = lc_attack_records[input[2]].field_06[7];
    descriptor.header[8] = 10;
    i = 0;
    for (; i < 20; ++i) {
        temporary_actor = &g_battle_scene_context->roster[i];
        if (temporary_actor->primary_class_id.word == 0 &&
            temporary_actor->secondary_class_id.word == 0)
            break;
    }
    battle_roster_init_actor_from_army_member(temporary_actor, 1);
    temporary_actor->formation_row = 7;
    temporary_actor->formation_column = 1;
    initialInput2 = input[2];
    temporary_actor->action_kind = 3;
    temporary_actor->action_id = initialInput2;
    identifierOrNumerator = battle_select_rear_row_first_target_index(temporary_actor);
    side = battle_actor_is_side_zero(temporary_actor);
    /* The real fourth producer argument and later scan limit have disjoint uses. */
    producerInputOrRepeatLimit = input[1];
    producer = battle_choose_best_pattern_target(identifierOrNumerator, descriptor.header[8], side,
                                                 producerInputOrRepeatLimit);
    /* Hard mode10 selects six producer iterations; later deletion only shrinks it. */
    battle_expand_target_pattern((BattleDispatchDescriptor *)&descriptor, descriptor.header[8],
                                 producer);
    lc_attack_expand_packet(&descriptor);
    lc_attack_pedra_begin(temporary_actor);
    lc_attack_retarget(&descriptor, input[2], temporary_actor);
    if (lc_rules(temporary_actor)->status != 255 && descriptor.header[4] == 8)
        descriptor.header[4] = 0;
    if (descriptor.count == 0) {
        lc_attack_finish(temporary_actor, 0);
        bzero(temporary_actor, 0xF8);
        return 0;
    }
    lc_attack_calculate(&descriptor, temporary_actor, temporary_actor, temporary_actor);
    narrowed = (s16)func_0025FD00(input[1]);
    time = 1;
    stream_tail()->wait++;
    battle_command_insert_without_actor(0x40, 0);
    stream_tail()->group++;
    maximum = 0;
    for (i = 0; i < descriptor.count; ++i) {
        special = 0;
        /* Actual ID address precedes the random/result phase of this MIPS word. */
        actor = battle_roster_lookup_actor(descriptor.ids[i]);
        if (actor == 0 || battle_actor_is_absent_or_has_flag_0(actor) != 0) {
            j = i;
            if (j < descriptor.count - 1) {
                do {
                    descriptor.ids[j] = descriptor.ids[j + 1];
                    descriptor.halfwords[j] = descriptor.halfwords[j + 1];
                    descriptor.bytes[j] = descriptor.bytes[j + 1];
                    descriptor.values[j] = descriptor.values[j + 1];
                    ++j;
                } while (j < descriptor.count - 1);
            }
            --i;
            --descriptor.count;
            continue;
        }
        lc_before = actor->hp;
        lc_attack_target_begin(actor);
        threshold = battle_compute_evasion_power((BattleRosterRecord *)actor);
        threshold = battle_compute_hit_chance((BattleRosterRecord *)temporary_actor,
                                              (BattleRosterRecord *)actor, descriptor.halfwords[i],
                                              threshold);
        mainFirst = rand();
        mainSecond = rand();
        third = rand();
        mainMix = ((mainFirst << 18) & 0x0C000000U) | (mainSecond << 15) | third;
        value = descriptor.values[i];
        primary = (u32)threshold > mainMix % 100U;
        descriptor.primary[i] = primary;
        secondary = 0;
        lists.modifier = 0;
        if (descriptor.header[4] == 8) {
            lists.modifier = descriptor.header[5];
            switch (descriptor.header[7]) {
            case 4:
                if (primary != 0) {
                    u32 halfFirst;
                    u32 halfSecond;
                    u32 halfMix;
                    halfFirst = rand();
                    halfSecond = rand();
                    third = rand();
                    halfMix = ((halfFirst << 18) & 0x0C000000U) | (halfSecond << 15) | third;
                    secondary = threshold / 2;
                    secondary = (u32)secondary > halfMix % 100U;
                }
                break;
            case 5:
                secondary = primary;
                break;
            case 6:
                if (primary != 0 && value >= actor->hp)
                    secondary = 1;
                break;
            case 2:
                secondary = 1;
                break;
            case 11:
                if (primary != 0) {
                    u32 quarterSecond;
                    u32 quarterMix;
                    u32 quarterThird;
                    secondary = rand();
                    quarterSecond = rand();
                    quarterThird = rand();
                    identifierOrNumerator = threshold;
                    if (identifierOrNumerator < 0)
                        identifierOrNumerator += 3;
                    quarterMix = (((u32)secondary << 18) & 0x0C000000U) | (quarterSecond << 15) |
                                 quarterThird;
                    secondary = identifierOrNumerator >> 2;
                    secondary = (u32)secondary > quarterMix % 100U;
                }
                break;
            default:
                break;
            }
            if (secondary != 0)
                secondary = battle_effect_passes_protection_check(lists.modifier, actor);
        }
        descriptor.secondary[i] = secondary;
        lc_calculated = value;
        if (descriptor.header[1] != 1) {
            if (descriptor.header[1] == 2) {
                if (descriptor.header[3] == 9 && battle_actor_secondary_class_is_45_to_48(actor))
                    value = 0;
                value = battle_actor_limit_hp_gain(actor, value);
                actor->hp += value;
                lc_attack_result_event(0x1f, time, actor, 2, value >> 8, value & 255, narrowed,
                                       stream_tail()->group, 0);
                actor->scheduled_time = time;
            } else {
                if (primary) {
                    if (!lc_attack_status(actor, descriptor.header[1], time)) {
                        lc_attack_result_event(0x1f, time, actor, 5, 0, 0, narrowed,
                                               stream_tail()->group, 0);
                    }
                } else if (descriptor.header[1] == 3 || descriptor.header[1] == 4 ||
                           descriptor.header[1] == 6 || descriptor.header[1] == 8 ||
                           descriptor.header[1] == 10 || descriptor.header[1] == 16) {
                    if (battle_actor_has_flag_1(actor) != 0 ||
                        battle_actor_has_flag_3(actor) != 0 ||
                        battle_actor_has_flag_2(actor) != 0) {
                        lc_attack_result_event(0x1f, time, actor, 0xF, 0, 0, narrowed,
                                               stream_tail()->group, 0xD);
                    } else {
                        lc_attack_result_event(0x1f, time, actor, 6, 0, 0, narrowed,
                                               stream_tail()->group, 0);
                    }
                } else {
                    lc_attack_result_event(0x1f, time, actor, 5, 0, 0, narrowed,
                                           stream_tail()->group, 0);
                }
                actor->scheduled_time = time;
            }
        } else if (primary != 0) {
            func_0022A7B8(actor, 0, time, value, narrowed, 0);
            mode = -1;
            if (lc_attack_records[input[2]].element == 10)
                mode = 1;
            else if (lc_attack_records[input[2]].element == 2)
                mode = 2;
            if (mode != -1) {
                producerInputOrRepeatLimit = descriptor.count;
                {
                    AttackPacket *repeatDescriptor = &descriptor;
                    int repeatCursor;
                    int repeatCount;
                    repeatCursor = i;
                    repeatCount = 0;
                    for (; repeatCursor < producerInputOrRepeatLimit; ++repeatCursor)
                        repeatCount +=
                            repeatDescriptor->ids[i] == repeatDescriptor->ids[repeatCursor];
                    repeated = repeatCount;
                }
                repeatPredicate = repeated ^ 1;
                if (repeatPredicate == 0)
                    special = battle_find_triggered_class_change((BattleRosterRecord *)actor, mode);
            }
            if (special != 0 && battle_actor_is_absent_or_has_flag_0(actor) == 0 &&
                battle_actor_has_flag_1(actor) == 0) {
                lc_attack_result_event(0x1F, time, actor, 13, value >> 8, value & 0xFF, narrowed,
                                       stream_tail()->group, (u8)special);
                battle_roster_change_actor_secondary_class(actor, special);
            } else {
                if (secondary != 0)
                    func_0022B06C(actor, &lists.modifier);
                lc_attack_result_event(0x1F, time, actor, 0, value >> 8, value & 0xFF, narrowed,
                                       stream_tail()->group, lists.modifier);
                actor->scheduled_time = time;
            }
        } else {
            value /= 2;
            if (value <= 0)
                value = 1;
            if (value >= 10000)
                value = 9999;
            lc_attack_result_event(0x1F, time, actor, 1, value >> 8, value & 0xFF, narrowed,
                                   stream_tail()->group, 0);
            func_0022A7B8(actor, 0, time, value, narrowed, 0);
            actor->scheduled_time = time;
        }
        if (lc_attack_scratch.context.repeatVisual && !lc_attack_scratch.context.resultStarted) {
            lc_attack_result_event(0x1f, time, actor, 5, 0, 0, narrowed, stream_tail()->group, 0);
            if (actor->scheduled_time < time)
                actor->scheduled_time = time;
        }
        lc_attack_record(temporary_actor, actor, descriptor.header[1] == 2 ? lc_calculated : value,
                         lc_before, primary, time);
        if (maximum < actor->scheduled_time)
            maximum = actor->scheduled_time;
    }
    for (i = 0; i < 20; ++i) {
        scanObject = battle_roster_lookup_actor(i);
        if (battle_actor_is_absent_or_has_flag_0(scanObject) != 0)
            continue;
        if (battle_actor_has_flag_12(scanObject) != 0)
            continue;
        if (battle_actor_is_side_one(scanObject) == 0 && (void *)temporary_actor != scanObject)
            break;
    }
    lists.single[0] = battle_roster_find_actor_index(scanObject);
    lists.single[1] = -1;
    --time;
    for (i = 0; i < descriptor.count; ++i) {
        lists.ids[i] = descriptor.ids[i];
        lists.flags[i] = 0;
    }
    lists.flags[i] = -1;
    lists.ids[i] = -1;
    lc_attack_spell_visual_targets(input[2], lists.ids, lists.flags);
    battle_command_insert_4_payload_words(0x16, time, 0,
                                          lc_attack_visual_program(input[2], input[1]),
                                          (int)lists.single, (int)lists.ids, (int)lists.flags);
    battle_command_insert_1_payload_word(0x3E, time, scanObject, 8);
    /* This final maximum update is otherwise dead. KMC late jump cleanup
       leaves its spill reload in the retail code; it does not set outTime. */
    if (maximum < time)
        maximum = time;
    *outTime += 0x200;
    attack_schedule()->minimum_time = *outTime;
    battle_command_insert_1_payload_word(0x20, *outTime, 0, stream_tail()->group);
    lc_attack_finish(temporary_actor, time);
    bzero(temporary_actor, 0xF8);
    return 1;
}
