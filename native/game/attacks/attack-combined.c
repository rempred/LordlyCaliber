#include "game/battle_clash.h"
#include "battle-state.h"
#include "common/bcopy.h"
#include "game/battle_resolution_record.h"
#include "game/combat_selector.h"
#include "game/combat_evaluator.h"
#include "game/battle_position_lookup.h"
#include "game/battle_child_sprite.h"
/* Adapted from accepted func_0022F580.c, SHA256 909a6cbb3af63b13510dc8cf2dd85a86d640425356b1b0ea9616a6e6a8762756.
 * The original source remains unchanged. */

typedef struct ResolutionPointers {
    BattleRosterRecord *values[3];
} ResolutionPointers;
typedef struct StateBlock {
    int words[4];
} StateBlock;

typedef struct ResolutionRecord {
    u8 bytes[5];
} ResolutionRecord;

/* This overlay retains the observed adjacent work/list storage. The evaluator
   clears six words but its terminated output has no established universal bound.
   The word view preserves writes into subsequent observed work fields. */
typedef union ResolutionTail {
    int words[66];
    struct {
        int evaluator[6];
        int selectedTimes[3];
        u8 unknown24[4];
        u8 mode;
        u8 unknown29[7];
        ResolutionPointers temporaryList;
        u8 unknown3C[4];
        int out0;
        int out1;
        int out2;
        int out3;
        u8 modifier;
        u8 unknown51[7];
        int selectedIds[4];
        int ids[20];
        int flags[20];
    } fields;
} ResolutionTail;

typedef struct ResolutionScratch {
    u8 raw[3];
    u8 unknown03[5];
    ResolutionPointers selectedList;
    u8 unknown14[4];
    ResolutionRecord records[3];
    u8 unknown27;
    AttackPacket descriptor;
    union {
        StateBlock blocks[5];
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } copiedState;
    ResolutionTail tail;
} ResolutionScratch;

#include "game/army_records.h"
extern const ResolutionPointers D_801F6C74;
extern unsigned int func_00022e60(void);
extern int rand(void);
extern int battle_effect_id_is_32_to_35_or_103(int);
extern void *battle_roster_lookup_actor(unsigned int index);
extern u8 battle_formation_row_to_rank(int);
extern int battle_roster_find_actor_index(void *);
extern int battle_roster_should_stop_actions(void);
extern int func_0020BFE4(void);
extern u8 battle_effect_id_to_attack_id(unsigned int);
extern int battle_art_get_action_pose_selector(int, int, int, int);
extern int class_get_row_attack_id(int, int, int);
extern void battle_command_insert_actor_only(int, int, void *);
extern void battle_command_insert_1_payload_word(int, int, void *, int);
extern void battle_command_insert_4_payload_words(int, int, void *, int, int, int, int);
extern void lc_attack_result_event(int, int, void *, int, int, int, int, int, int);
extern void func_0022A7B8(void *, int, int, int, int, int);
extern void func_0022B06C(void *, u8 *);
extern void func_0022EF50(void *);
extern int battle_actor_resolve_turn(void *, int *);
int battle_compute_alignment_delta(BattleRosterRecord *, BattleRosterRecord *);

int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
extern void battle_target_to_formation_pos(int, int *, int *);
extern int battle_choose_best_pattern_target(int, int, int, int);
extern u8 battle_resolve_combined_action_code(ResolutionRecord *, u32, u8 *);
extern int func_0025FD00(u16);

void lc_attack_group_begin(void *, int);
void lc_attack_retarget(void *, int, void *);
void lc_attack_record(void *, void *, int, int, int, int);
void lc_attack_finish(void *, int);
int lc_attack_status(void *, int, int);
int lc_attack_visual_program(int, int);
void lc_attack_target_begin(void *);

void lc_attack_expand_packet(void *);
void lc_attack_spell_visual_targets(int, int *, int *);
int lc_attack_combined(BattleResolutionRecord *input, int *outTime) {
    ResolutionScratch local;
    BattleRosterRecord *excluded;
    BattleRosterRecord *first_actor;
    BattleRosterRecord *object;
    BattleRosterRecord *resolved_actor;
    AttackPacket *repeatedDescriptor;
    const SquadRecord *initial;
    ResolutionRecord *recordPointer;
    int rawResultWord;
    int lc_before;
    int objectTime;
    int contextZero;
    int contextSelected;
    u32 i;
    int compactCount;
    int deletionIndex;
    int repeatedIndex;
    int transferIndex;
    int outputCount;
    int k;
    int producer;
    u32 survivors;
    int side;
    u32 selectedCount;
    u8 rawResult;
    int duration;
    int maximum;
    int time;
    int identifier;
    int quotientWork;
    int descriptorId;
    int initialThreshold;
    int threshold;
    int quarterWorking;
    int value;
    int primary;
    int secondary;
    int mode;
    int repeated;
    StateBlock *source;
    StateBlock *sourceEnd;
    StateBlock *destination;
    u8 narrowed;
    u8 rawInput;
    u8 suppress;
    int special;
    int action;
    int actionResult;
    u32 first;
    u32 second;
    u32 third;
    u32 mix;
    u32 mainMix;
    u32 mainFirst;
    u32 mainSecond;
    u32 rerollFirst;
    u32 rerollSecond;
    u32 rerollThird;
    u32 rerollMix;
    u32 halfFirst;
    u32 halfSecond;
    u32 halfMix;

    local.selectedList = D_801F6C74;
    bzero(local.tail.words, 0x18);
    excluded = 0;
    suppress = 0;
    maximum = 0;
    if (battle_actor_is_side_zero((BattleRosterRecord *)input->actors[0]) != 0)
        initial = &g_squad_records[g_battle_side0_source.squad_index];
    else
        initial = &g_squad_records[g_battle_side1_source.squad_index];
    identifier = (int)func_00022e60();
    /* The real quotient and later guard share one work word. This keeps
     * KMC's guard promotion in the retail register without an extra move. */
    quotientWork = identifier / 100;
    identifier -= quotientWork * 100;
    if (initial->field_0C < identifier)
        return 0;

    survivors = 0;
    selectedCount = 0;
    for (i = 0; i < 3; ++i) {
        first_actor = (BattleRosterRecord *)input->actors[i];
        if (battle_actor_is_absent_or_has_flag_0(first_actor) != 0 ||
            battle_actor_has_flag_1(first_actor) != 0 ||
            battle_actor_has_flag_3(first_actor) != 0 || battle_actor_has_flag_2(first_actor) != 0)
            continue;
        if (first_actor->actions_used != g_battle_command_stream->word_00 ||
            first_actor->actions_used >= first_actor->action_limit)
            continue;
        func_0022EF50(first_actor);
        ++survivors;
        if (first_actor->action_kind != 3) {
            excluded = first_actor;
        } else {
            local.raw[selectedCount] = lc_attack_records[first_actor->action_id].element;
            if (local.raw[selectedCount] >= 7) {
                excluded = first_actor;
            } else {
                if (battle_effect_id_is_32_to_35_or_103(attack_timing(first_actor)->effect_id) != 0)
                    (*attack_target(first_actor)) =
                        battle_select_target_by_recoverable_hp_ratio(first_actor);
                else
                    (*attack_target(first_actor)) = battle_select_rear_row_first_target_index(
                        (BattleRosterRecord *)first_actor);
                local.selectedList.values[selectedCount++] = first_actor;
            }
        }
    }
    if (selectedCount < 2)
        return 0;
    if (battle_actor_get_targeting_tactic(local.selectedList.values[0]) == 1)
        return 0;
    if (selectedCount == 2) {
        if ((*attack_target(local.selectedList.values[0])) !=
            (*attack_target(local.selectedList.values[1])))
            return 0;
    } else {
        if ((*attack_target(local.selectedList.values[0])) ==
            (*attack_target(local.selectedList.values[1]))) {
            if ((*attack_target(local.selectedList.values[0])) !=
                (*attack_target(local.selectedList.values[2]))) {
                excluded = local.selectedList.values[2];
                selectedCount = 2;
            }
        } else if ((*attack_target(local.selectedList.values[0])) ==
                   (*attack_target(local.selectedList.values[2]))) {
            excluded = local.selectedList.values[1];
            selectedCount = 2;
            local.selectedList.values[1] = local.selectedList.values[2];
        } else if ((*attack_target(local.selectedList.values[1])) ==
                       (*attack_target(local.selectedList.values[2])) &&
                   (*attack_target(local.selectedList.values[0])) !=
                       (*attack_target(local.selectedList.values[2]))) {
            excluded = local.selectedList.values[0];
            selectedCount = 2;
            local.selectedList.values[0] = local.selectedList.values[1];
            local.selectedList.values[1] = local.selectedList.values[2];
        }
    }
    for (i = 0; i < selectedCount; ++i) {
        /* This body-local base preserves separate record/list induction. */
        ResolutionRecord *recordBase = local.records;
        recordBase[i].bytes[0] = attack_timing(local.selectedList.values[i])->effect_id;
    }
    recordPointer = local.records;
    rawResult =
        battle_resolve_combined_action_code(recordPointer, selectedCount, &local.tail.fields.mode);
    quotientWork = rawResult;
    if (quotientWork == 0xFF)
        return 0;
    rawInput = battle_effect_id_to_attack_id(quotientWork);
    if (selectedCount == 2 && survivors == 3) {
        battle_actor_resolve_turn(excluded, outTime);
        if (battle_roster_should_stop_actions() != 0)
            return 1;
    } else if (selectedCount == 3 && survivors == 3) {
        local.tail.fields.temporaryList = D_801F6C74;
        compactCount = 0;
        for (i = 0; i < 3; ++i) {
            if ((recordPointer[i].bytes[3] & 1) != 0)
                local.tail.fields.temporaryList.values[compactCount++] =
                    local.selectedList.values[i];
            else {
                battle_actor_resolve_turn(local.selectedList.values[i], outTime);
                if (battle_roster_should_stop_actions() != 0)
                    return 1;
            }
        }
        selectedCount = compactCount;
        bcopy(local.tail.fields.temporaryList.values, local.selectedList.values, 12);
    }
    for (i = 0; i < selectedCount; ++i) {
        local.raw[i] = lc_attack_records[local.selectedList.values[i]->action_id].element;
        if (local.raw[i] == 8)
            local.raw[i] = battle_actor_resolve_equipment_element(local.selectedList.values[i]);
    }
    bzero(&local.descriptor, 0x80);
    rawResultWord = rawResult;
    local.descriptor.header[0] = lc_attack_records[rawInput].field_06[0];
    local.descriptor.header[1] = lc_attack_records[rawInput].field_06[1];
    local.descriptor.header[2] = lc_attack_records[rawInput].field_06[2];
    local.descriptor.header[3] = lc_attack_records[rawInput].field_06[3];
    local.descriptor.header[4] = lc_attack_records[rawInput].field_06[4];
    local.descriptor.header[5] = lc_attack_records[rawInput].field_06[5];
    local.descriptor.header[6] = lc_attack_records[rawInput].field_06[6];
    local.descriptor.header[7] = lc_attack_records[rawInput].field_06[7];
    if (battle_effect_id_is_32_to_35_or_103(rawResultWord) != 0) {
        producer = battle_select_target_by_recoverable_hp_ratio(local.selectedList.values[0]);
        side = battle_actor_is_side_zero(local.selectedList.values[0]) == 0;
        producer = battle_choose_best_pattern_target(producer, local.tail.fields.mode, side,
                                                     rawResultWord);
    } else {
        producer = battle_select_rear_row_first_target_index(
            (BattleRosterRecord *)local.selectedList.values[0]);
        side = battle_actor_is_side_zero(local.selectedList.values[0]);
        producer = battle_choose_best_pattern_target(producer, local.tail.fields.mode, side,
                                                     rawResultWord);
    }
    local.descriptor.header[8] = local.tail.fields.mode;
    battle_expand_target_pattern((BattleDispatchDescriptor *)&local.descriptor,
                                 local.tail.fields.mode, producer);
    lc_attack_expand_packet(&local.descriptor);
    lc_attack_group_begin(local.selectedList.values[0], rawInput);
    lc_attack_retarget(&local.descriptor, rawInput, local.selectedList.values[0]);
    if (lc_rules(local.selectedList.values[0])->status != 255 && local.descriptor.header[4] == 8)
        local.descriptor.header[4] = 0;
    if (lc_rules(local.selectedList.values[0])->after != 255 && local.descriptor.header[4] == 11)
        local.descriptor.header[4] = 0;
    if (local.descriptor.count == 0) {
        for (i = 0; i < selectedCount; ++i) {
            stream_tail()->wait++;
            first_actor = local.selectedList.values[i];
            {
                int incomingTime;
                int zeroWork;
                zeroWork = first_actor->scheduled_time;
                incomingTime = *outTime;
                if (zeroWork < incomingTime)
                    zeroWork = incomingTime;
                first_actor->scheduled_time = zeroWork;
                contextZero = attack_schedule()->minimum_time;
                {
                    int publication = contextZero;
                    if ((u32)contextZero < (u32)zeroWork)
                        publication = zeroWork;
                    first_actor->scheduled_time = publication;
                    battle_command_insert_actor_only(0x1C, publication, first_actor);
                }
            }
            first_actor->actions_used++;
            contextZero = first_actor->scheduled_time;
            objectTime = contextZero;
            *outTime = objectTime;
        }
        lc_attack_finish(local.selectedList.values[0], *outTime);
        return 0;
    }
    lc_attack_calculate(&local.descriptor, (BattleRosterRecord *)local.selectedList.values[0],
                        (BattleRosterRecord *)local.selectedList.values[1],
                        (BattleRosterRecord *)local.selectedList.values[2]);
    narrowed = func_0025FD00(rawResult);
    source =
        (StateBlock *)&((ChildView *)local.selectedList.values[0]->primary_children[0])->record;
    destination = local.copiedState.blocks;
    sourceEnd = source + 5;
    do {
        *destination++ = *source++;
    } while (source != sourceEnd);
    func_001F0E64(
        &local.copiedState.record,
        battle_art_get_action_pose_selector(local.selectedList.values[0]->primary_class_id.word,
                                            local.selectedList.values[0]->secondary_class_id.word,
                                            local.selectedList.values[0]->action_id, 0) &
            0xFF);
    duration =
        func_001F197C(local.selectedList.values[0], &local.copiedState.evaluator, local.tail.words);
    if (func_0020BFE4() == 0) {
        duration = 10;
        local.tail.words[0] = 5;
    }
    time = *outTime - local.tail.words[0];
    for (i = 0; i < selectedCount; ++i)
        if (time < local.selectedList.values[i]->scheduled_time)
            time = local.selectedList.values[i]->scheduled_time;
    for (i = 0; i < local.descriptor.count; ++i) {
        descriptorId = local.descriptor.ids[i];
        if (descriptorId < 20)
            resolved_actor = battle_roster_lookup_actor(descriptorId);
        else {
            battle_target_to_formation_pos(descriptorId, &local.tail.fields.out0,
                                           &local.tail.fields.out1);
            resolved_actor = battle_roster_find_actor_at_position(local.tail.fields.out0,
                                                                  local.tail.fields.out1);
        }
        if (time < resolved_actor->scheduled_time)
            time = resolved_actor->scheduled_time;
    }
    stream_tail()->wait++;
    for (i = 0; i < selectedCount; ++i) {
        action = (u8)class_get_row_attack_id(
            local.selectedList.values[i]->primary_class_id.bytes.low,
            local.selectedList.values[i]->secondary_class_id.bytes.low,
            battle_formation_row_to_rank(local.selectedList.values[i]->formation_row) & 0xFF);
        actionResult = battle_art_get_action_pose_selector(
                           local.selectedList.values[i]->primary_class_id.word,
                           local.selectedList.values[i]->secondary_class_id.word, action, 0) &
                       0xFF;
        first_actor = local.selectedList.values[i];
        objectTime = first_actor->scheduled_time;
        if (objectTime < time)
            objectTime = time;
        first_actor->scheduled_time = objectTime;
        contextSelected = attack_schedule()->minimum_time;
        {
            int publication = contextSelected;
            if ((u32)contextSelected < (u32)objectTime)
                publication = objectTime;
            first_actor->scheduled_time = publication;
            battle_command_insert_actor_only(0x1C, publication, first_actor);
        }
        first_actor->actions_used++;
        contextSelected = first_actor->scheduled_time;
        time = contextSelected;
        local.tail.fields.selectedTimes[i] = time;
        if (func_0020BFE4() != 0)
            battle_command_insert_4_payload_words(0xB, time, local.selectedList.values[i], 0xFF,
                                                  action, rawResult, actionResult);
        else
            battle_command_insert_4_payload_words(0xB, time, local.selectedList.values[i], 0,
                                                  action, rawResult, 0);
        battle_command_insert_1_payload_word(0x3E, time, local.selectedList.values[i],
                                             local.raw[i]);
    }
    stream_tail()->group++;
    ++time;
    if (local.descriptor.header[8] != 8 && local.descriptor.header[8] != 9 &&
        local.descriptor.header[8] != 10) {
        if (producer >= 47)
            suppress = 1;
        else if (producer >= 20) {
            battle_target_to_formation_pos(producer, &local.tail.fields.out2,
                                           &local.tail.fields.out3);
            first_actor = battle_roster_find_actor_at_position(local.tail.fields.out2,
                                                               local.tail.fields.out3);
            if (battle_actor_is_absent_or_has_flag_0(first_actor) != 0)
                suppress = 1;
        }
    }
    for (i = 0; i < local.descriptor.count; ++i) {
        special = 0;
        object = battle_roster_lookup_actor(local.descriptor.ids[i]);
        if (object == 0 || battle_actor_is_absent_or_has_flag_0(object) != 0) {
            deletionIndex = i;
            if (deletionIndex < local.descriptor.count - 1) {
                do {
                    local.descriptor.ids[deletionIndex] = local.descriptor.ids[deletionIndex + 1];
                    local.descriptor.halfwords[deletionIndex] =
                        local.descriptor.halfwords[deletionIndex + 1];
                    local.descriptor.bytes[deletionIndex] =
                        local.descriptor.bytes[deletionIndex + 1];
                    local.descriptor.values[deletionIndex] =
                        local.descriptor.values[deletionIndex + 1];
                    ++deletionIndex;
                } while (deletionIndex < local.descriptor.count - 1);
            }
            --i;
            --local.descriptor.count;
            continue;
        }
        lc_before = object->hp;
        lc_attack_target_begin(object);
        initialThreshold = battle_compute_evasion_power((BattleRosterRecord *)object);
        threshold =
            battle_compute_hit_chance((BattleRosterRecord *)local.selectedList.values[0], object,
                                      local.descriptor.halfwords[i], initialThreshold);
        mainFirst = rand();
        mainSecond = rand();
        third = rand();
        mainMix = ((mainFirst << 18) & 0x0C000000U) | (mainSecond << 15) | third;
        value = local.descriptor.values[i];
        primary = (u32)threshold > (mainMix % 100U);
        if (local.descriptor.header[3] == 9) {
            if (battle_actor_secondary_class_is_45_to_48(object) != 0) {
                value = 0;
                primary = 0;
            }
        } else if (local.descriptor.header[3] == 8) {
            rerollFirst = rand();
            rerollSecond = rand();
            rerollThird = rand();
            primary = threshold * 3 / 4;
            rerollMix = ((rerollFirst << 18) & 0x0C000000U) | (rerollSecond << 15) | rerollThird;
            primary = (u32)primary > (rerollMix % 100U);
        }
        if (primary != 0)
            primary = battle_effect_passes_protection_check(local.descriptor.header[1], object);
        local.descriptor.primary[i] = primary;
        secondary = 0;
        local.tail.fields.modifier = 0;
        if (local.descriptor.header[4] == 8) {
            local.tail.fields.modifier = local.descriptor.header[5];
            switch (local.descriptor.header[7]) {
            case 4:
                if (primary != 0) {
                    halfFirst = rand();
                    halfSecond = rand();
                    third = rand();
                    secondary = threshold / 2;
                    halfMix = ((halfFirst << 18) & 0x0C000000U) | (halfSecond << 15) | third;
                    secondary = (u32)secondary > (halfMix % 100U);
                }
                break;
            case 5:
                secondary = primary;
                break;
            case 6:
                if (primary != 0 && value >= object->hp)
                    secondary = 1;
                break;
            case 2:
                secondary = 1;
                break;
            case 11:
                if (primary != 0) {
                    quarterWorking = threshold;
                    first = rand();
                    second = rand();
                    third = rand();
                    secondary = quarterWorking / 4;
                    mix = ((first << 18) & 0x0C000000U) | (second << 15) | third;
                    secondary = (u32)secondary > (mix % 100U);
                }
                break;
            default:
                break;
            }
            if (secondary != 0)
                secondary =
                    battle_effect_passes_protection_check(local.tail.fields.modifier, object);
        }
        local.descriptor.secondary[i] = secondary;
        if (local.descriptor.header[1] == 3 || local.descriptor.header[1] == 5 ||
            local.descriptor.header[1] == 6 || local.descriptor.header[1] == 11 ||
            local.descriptor.header[1] == 16) {
            int hitTime = time + local.tail.words[0];
            if (primary) {
                if (!lc_attack_status(object, local.descriptor.header[1], hitTime)) {
                    lc_attack_result_event(0x1F, hitTime, object, 5, 0, 0, narrowed,
                                           stream_tail()->group, 0);
                }
            } else if (local.descriptor.header[1] == 3 || local.descriptor.header[1] == 6 ||
                       local.descriptor.header[1] == 16) {
                if (battle_actor_has_flag_1(object) != 0 || battle_actor_has_flag_3(object) != 0 ||
                    battle_actor_has_flag_2(object) != 0) {
                    lc_attack_result_event(0x1F, hitTime, object, 0xF, 0, 0, narrowed,
                                           stream_tail()->group, 0xD);
                } else {
                    lc_attack_result_event(0x1F, hitTime, object, 6, 0, 0, narrowed,
                                           stream_tail()->group, 0);
                }
            } else {
                lc_attack_result_event(0x1F, hitTime, object, 5, 0, 0, narrowed,
                                       stream_tail()->group, 0);
            }
            object->scheduled_time = hitTime;
        } else if (local.descriptor.header[1] == 1) {
            if (primary != 0) {
                func_0022A7B8(object, 0, time + local.tail.words[0], value, narrowed, 0);
                mode = -1;
                if (lc_attack_records[rawInput].element == 10)
                    mode = 1;
                else if (lc_attack_records[rawInput].element == 2)
                    mode = 2;
                if (mode != -1) {
                    repeatedDescriptor = &local.descriptor;
                    /* The real counter initialization follows the index here
                     * to preserve KMC scheduling before delay-slot filling. */
                    for (repeatedIndex = i, repeated = 0; repeatedIndex < local.descriptor.count;
                         ++repeatedIndex)
                        repeated +=
                            repeatedDescriptor->ids[i] == repeatedDescriptor->ids[repeatedIndex];
                    if ((repeated ^ 1) == 0)
                        special =
                            battle_find_triggered_class_change((BattleRosterRecord *)object, mode);
                }
                if (special != 0 && battle_actor_is_absent_or_has_flag_0(object) == 0 &&
                    battle_actor_has_flag_1(object) == 0) {
                    lc_attack_result_event(0x1F, time + local.tail.words[0], object, 13, value >> 8,
                                           value & 0xFF, narrowed, stream_tail()->group,
                                           (u8)special);
                    battle_roster_change_actor_secondary_class(object, special);
                } else {
                    if (secondary != 0)
                        func_0022B06C(object, &local.tail.fields.modifier);
                    else
                        local.tail.fields.modifier = 0;
                    lc_attack_result_event(0x1F, time + local.tail.words[0], object, 0, value >> 8,
                                           value & 0xFF, narrowed, stream_tail()->group,
                                           local.tail.fields.modifier);
                    object->scheduled_time = time + local.tail.words[0];
                }
            } else {
                value /= 2;
                if (value <= 0)
                    value = 1;
                if (value >= 10000)
                    value = 9999;
                lc_attack_result_event(0x1F, time + local.tail.words[0], object, 1, value >> 8,
                                       value & 0xFF, narrowed, stream_tail()->group, 0);
                func_0022A7B8(object, 0, time + local.tail.words[0], value, narrowed, 0);
                object->scheduled_time = time + local.tail.words[0];
            }
            if (battle_actor_is_absent_or_has_flag_0(object) != 0 &&
                battle_actor_is_side_zero(local.selectedList.values[0]) != 0) {
                for (transferIndex = 0; transferIndex < selectedCount; ++transferIndex) {
                    k = battle_compute_alignment_delta(
                        (BattleRosterRecord *)local.selectedList.values[transferIndex],
                        (BattleRosterRecord *)object);
                    if (k != 0) {
                        local.selectedList.values[transferIndex]->alignment += k;
                        battle_command_insert_1_payload_word(
                            0x3F, local.tail.fields.selectedTimes[transferIndex],
                            local.selectedList.values[transferIndex], k);
                    }
                }
            }
        } else if (local.descriptor.header[1] == 2) {
            k = battle_actor_limit_hp_gain(object, value);
            object->hp += k;
            if (secondary != 0)
                func_0022B06C(object, &local.tail.fields.modifier);
            else
                local.tail.fields.modifier = 0;
            lc_attack_result_event(0x1F, time + local.tail.words[0], object, 2, value >> 8,
                                   value & 0xFF, narrowed, stream_tail()->group,
                                   local.tail.fields.modifier);
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 8) {
            if (primary != 0) {
                object->battle_flags |= 8;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                lc_attack_result_event(0x1F, time + local.tail.words[0], object, 3, 0, 0, narrowed,
                                       stream_tail()->group, local.tail.fields.modifier);
            } else {
                lc_attack_result_event(0x1F, time + local.tail.words[0], object, 6, 0, 0, narrowed,
                                       stream_tail()->group, 0);
            }
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 10) {
            if (primary != 0) {
                object->battle_flags |= 16;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                lc_attack_result_event(0x1F, time + local.tail.words[0], object, 7, 0, 0, narrowed,
                                       stream_tail()->group, local.tail.fields.modifier);
            } else {
                lc_attack_result_event(0x1F, time + local.tail.words[0], object, 6, 0, 0, narrowed,
                                       stream_tail()->group, 0);
            }
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 4) {
            if (primary != 0) {
                object->battle_flags |= 4;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                lc_attack_result_event(0x1F, time + local.tail.words[0], object, 4, 0, 0, narrowed,
                                       stream_tail()->group, local.tail.fields.modifier);
            } else {
                lc_attack_result_event(0x1F, time + local.tail.words[0], object, 6, 0, 0, narrowed,
                                       stream_tail()->group, local.tail.fields.modifier);
            }
            object->scheduled_time = time + local.tail.words[0];
        }
        if (lc_attack_scratch.context.repeatVisual && !lc_attack_scratch.context.resultStarted) {
            int hitTime = time + local.tail.words[0];
            lc_attack_result_event(0x1F, hitTime, object, 5, 0, 0, narrowed, stream_tail()->group,
                                   0);
            if (object->scheduled_time < hitTime)
                object->scheduled_time = hitTime;
        }
        lc_attack_record(local.selectedList.values[0], object, value, lc_before, primary,
                         time + local.tail.words[0]);
        if (maximum < object->scheduled_time)
            maximum = object->scheduled_time;
    }
    lc_attack_finish(local.selectedList.values[0], time + local.tail.words[0]);
    --time;
    outputCount = 0;
    for (i = 0; i < selectedCount; ++i)
        local.tail.fields.selectedIds[i] =
            battle_roster_find_actor_index(local.selectedList.values[i]);
    local.tail.fields.selectedIds[i] = -1;
    if (local.descriptor.header[8] != 8 && local.descriptor.header[8] != 9 &&
        local.descriptor.header[8] != 10) {
        if (suppress != 0) {
            local.tail.fields.ids[outputCount] = producer;
            local.tail.fields.flags[outputCount++] = 0;
        }
    }
    for (i = 0; i < local.descriptor.count; ++i) {
        local.tail.fields.ids[outputCount] = local.descriptor.ids[i];
        local.tail.fields.flags[outputCount++] = local.descriptor.secondary[i];
    }
    local.tail.fields.flags[outputCount] = -1;
    local.tail.fields.ids[outputCount] = -1;
    lc_attack_spell_visual_targets(rawInput, local.tail.fields.ids, local.tail.fields.flags);
    battle_command_insert_4_payload_words(0x16, time + local.tail.words[0], 0,
                                          lc_attack_visual_program(rawInput, rawResult),
                                          (int)local.tail.fields.selectedIds,
                                          (int)local.tail.fields.ids, (int)local.tail.fields.flags);
    if (maximum < time + local.tail.words[0])
        maximum = time + local.tail.words[0];
    for (i = 0; i < selectedCount; ++i) {
        attack_timing(local.selectedList.values[i])->duration[0] = local.tail.words[0];
        if (duration >= maximum - time - local.tail.words[0])
            attack_timing(local.selectedList.values[i])->duration[1] = duration;
        else
            attack_timing(local.selectedList.values[i])->duration[1] =
                maximum - time - local.tail.words[0];
        attack_timing(local.selectedList.values[i])->duration[2] = 0;
        local.selectedList.values[i]->scheduled_time =
            time + local.tail.words[0] + attack_timing(local.selectedList.values[i])->duration[1];
        if ((u32)*outTime < (u32)local.selectedList.values[i]->scheduled_time)
            *outTime = local.selectedList.values[i]->scheduled_time;
    }
    *outTime += 0x200;
    attack_schedule()->minimum_time = *outTime;
    battle_command_insert_1_payload_word(0x20, *outTime, 0, stream_tail()->group);
    return 1;
}
