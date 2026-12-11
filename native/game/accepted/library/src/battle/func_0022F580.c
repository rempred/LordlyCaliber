#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/loader_scene.h"
#include "common/bcopy.h"
#include "game/battle_scene.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_predicates.h"
#include "game/battle_resolution_record.h"

#include "game/battle_record_flag.h"

#include "game/combat_selector.h"
#include "game/combat_evaluator.h"
#include "game/battle_position_lookup.h"


typedef struct ResolutionObject {
    u8 *first_primary_child;
    u8 unknown04[0x1C];
    u16 hp;
    u8 unknown22[0x12];
    u8 alignment;
    u8 unknown35[0xB];
    u32 battle_flags;
    u8 unknown44[4];
    int primary_class_id;
    int secondary_class_id;
    u8 unknown50[4];
    int formation_column;
    int formation_row;
    u8 unknown5C[0xC];
    int target_actor_index;
    int actions_used;
    int action_limit;
    u8 unknown74[4];
    u8 action_kind;
    u8 unknown79[3];
    u32 action_id;
    int field80;
    int field84;
    int field88;
    int field8C;
    int field90;
    int scheduled_time;
    u8 unknown98[0x60];
} ResolutionObject;

typedef struct ResolutionPointers { ResolutionObject *values[3]; } ResolutionPointers;
typedef struct StateBlock { int words[4]; } StateBlock;

typedef struct ResolutionRecord { u8 bytes[5]; } ResolutionRecord;
typedef struct InputRecord { u8 bytes[16]; } InputRecord;

/* This overlay retains the observed adjacent work/list storage. The evaluator
   clears six words but its terminated output has no established universal bound.
   The word view preserves writes into subsequent observed work fields. */
typedef union ResolutionTail {
    int words[50];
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
        int ids[12];
        int flags[12];
    } fields;
} ResolutionTail;

typedef struct ResolutionScratch {
    u8 raw[3];
    u8 unknown03[5];
    ResolutionPointers selectedList;
    u8 unknown14[4];
    ResolutionRecord records[3];
    u8 unknown27;
    ResolutionDescriptor descriptor;
    union {
        StateBlock blocks[5];
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } copiedState;
    ResolutionTail tail;
} ResolutionScratch;

extern InputRecord g_battle_action_table[];
extern const ResolutionPointers D_801F6C74;
extern void func_00023780(void *, u32);
extern unsigned int func_00022e60(void);
extern int rand(void);
extern int func_0020C364(int);
extern void *battle_roster_lookup_actor(unsigned int index);
extern u8 battle_formation_row_to_rank(int);
extern int battle_roster_find_actor_index(void *);
extern int func_0020F8DC(void);
extern int func_0020BFE4(void);
extern u8 func_002014C4(unsigned int);
extern int func_00201798(int, int, int, int);
extern int class_get_row_attack_id(int, int, int);
extern void func_0021D200(int, int, void *);
extern void func_0021D230(int, int, void *, int);
extern void func_0021D2C0(int, int, void *, int, int, int, int);
extern void func_0021D334(int, int, void *, int, int, int, int, int, int);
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
extern u8 func_002397D4(ResolutionRecord *, u32, u8 *);

int func_0022F580(BattleResolutionRecord *input, int *outTime)
{
    ResolutionScratch local;
    ResolutionObject *excluded;
    ResolutionObject *first_actor;
    ResolutionObject *object;
    ResolutionObject *resolved_actor;
    ResolutionDescriptor *repeatedDescriptor;
    const SquadRecord *initial;
    ResolutionRecord *recordPointer;
    int rawResultWord;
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
    int copyWord;
    int idOffset;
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
    int halfAddress;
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
    func_00023780(local.tail.words, 0x18);
    excluded = 0;
    suppress = 0;
    maximum = 0;
    if (battle_actor_is_side_zero((ResolutionObject *)input->actors[0]) != 0)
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
        first_actor = (ResolutionObject *)input->actors[i];
        if (battle_actor_is_absent_or_has_flag_0(first_actor) != 0 || battle_actor_has_flag_1(first_actor) != 0 ||
            battle_actor_has_flag_3(first_actor) != 0 || battle_actor_has_flag_2(first_actor) != 0)
            continue;
        if (first_actor->actions_used != (int)g_battle_command_stream->word_00 || first_actor->actions_used >= first_actor->action_limit)
            continue;
        func_0022EF50(first_actor);
        ++survivors;
        if (first_actor->action_kind != 3) {
            excluded = first_actor;
        } else {
            local.raw[selectedCount] = g_battle_action_table[first_actor->action_id].bytes[1];
            if (local.raw[selectedCount] >= 7) {
                excluded = first_actor;
            } else {
                if (func_0020C364(first_actor->field80) != 0)
                    first_actor->target_actor_index = func_002340EC(first_actor);
                else
                    first_actor->target_actor_index = func_00233F94((BattleRosterRecord *)first_actor);
                local.selectedList.values[selectedCount++] = first_actor;
            }
        }
    }
    if (selectedCount < 2)
        return 0;
    if (func_0020D814(local.selectedList.values[0]) == 1)
        return 0;
    if (selectedCount == 2) {
        if (local.selectedList.values[0]->target_actor_index != local.selectedList.values[1]->target_actor_index)
            return 0;
    } else {
        if (local.selectedList.values[0]->target_actor_index == local.selectedList.values[1]->target_actor_index) {
            if (local.selectedList.values[0]->target_actor_index != local.selectedList.values[2]->target_actor_index) {
                excluded = local.selectedList.values[2];
                selectedCount = 2;
            }
        } else if (local.selectedList.values[0]->target_actor_index == local.selectedList.values[2]->target_actor_index) {
            excluded = local.selectedList.values[1];
            selectedCount = 2;
            local.selectedList.values[1] = local.selectedList.values[2];
        } else if (local.selectedList.values[1]->target_actor_index == local.selectedList.values[2]->target_actor_index &&
                   local.selectedList.values[0]->target_actor_index != local.selectedList.values[2]->target_actor_index) {
            excluded = local.selectedList.values[0];
            selectedCount = 2;
            local.selectedList.values[0] = local.selectedList.values[1];
            local.selectedList.values[1] = local.selectedList.values[2];
        }
    }
    for (i = 0; i < selectedCount; ++i) {
        /* This body-local base preserves separate record/list induction. */
        ResolutionRecord *recordBase = local.records;
        recordBase[i].bytes[0] = local.selectedList.values[i]->field80;
    }
    recordPointer = local.records;
    rawResult = func_002397D4(recordPointer, selectedCount, &local.tail.fields.mode);
    quotientWork = rawResult;
    if (quotientWork == 0xFF)
        return 0;
    rawInput = func_002014C4(quotientWork);
    if (selectedCount == 2 && survivors == 3) {
        battle_actor_resolve_turn(excluded, outTime);
        if (func_0020F8DC() != 0)
            return 1;
    } else if (selectedCount == 3 && survivors == 3) {
        local.tail.fields.temporaryList = D_801F6C74;
        compactCount = 0;
        for (i = 0; i < 3; ++i) {
            if ((recordPointer[i].bytes[3] & 1) != 0)
                local.tail.fields.temporaryList.values[compactCount++] = local.selectedList.values[i];
            else {
                battle_actor_resolve_turn(local.selectedList.values[i], outTime);
                if (func_0020F8DC() != 0)
                    return 1;
            }
        }
        selectedCount = compactCount;
        func_00023460(local.tail.fields.temporaryList.values, local.selectedList.values, 12);
    }
    for (i = 0; i < selectedCount; ++i) {
        local.raw[i] = g_battle_action_table[local.selectedList.values[i]->action_id].bytes[1];
        if (local.raw[i] == 8)
            local.raw[i] = func_00233568(local.selectedList.values[i]);
    }
    func_00023780(&local.descriptor, 0x80);
    rawResultWord = rawResult;
    local.descriptor.header[0] = g_battle_action_table[rawInput].bytes[2];
    local.descriptor.header[1] = g_battle_action_table[rawInput].bytes[3];
    local.descriptor.header[2] = g_battle_action_table[rawInput].bytes[4];
    local.descriptor.header[3] = g_battle_action_table[rawInput].bytes[5];
    local.descriptor.header[4] = g_battle_action_table[rawInput].bytes[6];
    local.descriptor.header[5] = g_battle_action_table[rawInput].bytes[7];
    local.descriptor.header[6] = g_battle_action_table[rawInput].bytes[8];
    local.descriptor.header[7] = g_battle_action_table[rawInput].bytes[9];
    if (func_0020C364(rawResultWord) != 0) {
        producer = func_002340EC(local.selectedList.values[0]);
        side = battle_actor_is_side_zero(local.selectedList.values[0]) == 0;
        producer = battle_choose_best_pattern_target(producer, local.tail.fields.mode, side, rawResultWord);
    } else {
        producer = func_00233F94((BattleRosterRecord *)local.selectedList.values[0]);
        side = battle_actor_is_side_zero(local.selectedList.values[0]);
        producer = battle_choose_best_pattern_target(producer, local.tail.fields.mode, side, rawResultWord);
    }
    local.descriptor.header[8] = local.tail.fields.mode;
    battle_expand_target_pattern(&local.descriptor, local.tail.fields.mode, producer);
    if (local.descriptor.count == 0) {
        for (i = 0; i < selectedCount; ++i) {
            g_battle_command_stream->wait++;
            first_actor = local.selectedList.values[i];
            {
                int incomingTime;
                int zeroWork;
                zeroWork = first_actor->scheduled_time;
                incomingTime = *outTime;
                if (zeroWork < incomingTime)
                    zeroWork = incomingTime;
                first_actor->scheduled_time = zeroWork;
                contextZero = *(int *)&g_battle_command_stream->field_825[3];
                {
                    int publication = contextZero;
                    if ((u32)contextZero < (u32)zeroWork)
                        publication = zeroWork;
                    first_actor->scheduled_time = publication;
                    func_0021D200(0x1C, publication, first_actor);
                }
            }
            first_actor->actions_used++;
            contextZero = first_actor->scheduled_time;
            objectTime = contextZero;
            *outTime = objectTime;
        }
        return 0;
    }
    battle_evaluate_combined_attack_amounts(&local.descriptor, (BattleRosterRecord *)local.selectedList.values[0], (BattleRosterRecord *)local.selectedList.values[1], (BattleRosterRecord *)local.selectedList.values[2]);
    narrowed = func_0025FD00((u16)rawResult);
    source = (StateBlock *)(local.selectedList.values[0]->first_primary_child + 0x44);
    destination = local.copiedState.blocks;
    sourceEnd = (StateBlock *)(local.selectedList.values[0]->first_primary_child + 0x94);
    do {
        *destination++ = *source++;
    } while (source != sourceEnd);
    func_001F0E64(&local.copiedState.record,
        func_00201798(local.selectedList.values[0]->primary_class_id, local.selectedList.values[0]->secondary_class_id,
                      local.selectedList.values[0]->action_id, 0) & 0xFF);
    duration = func_001F197C(local.selectedList.values[0], &local.copiedState.evaluator, local.tail.words);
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
            battle_target_to_formation_pos(descriptorId, &local.tail.fields.out0, &local.tail.fields.out1);
            resolved_actor = battle_roster_find_actor_at_position(local.tail.fields.out0, local.tail.fields.out1);
        }
        if (time < resolved_actor->scheduled_time)
            time = resolved_actor->scheduled_time;
    }
    g_battle_command_stream->wait++;
    for (i = 0; i < selectedCount; ++i) {
        action = (u8)class_get_row_attack_id(((u8 *)&local.selectedList.values[i]->primary_class_id)[3],
                              ((u8 *)&local.selectedList.values[i]->secondary_class_id)[3],
                              battle_formation_row_to_rank(local.selectedList.values[i]->formation_row) & 0xFF);
        actionResult = func_00201798(local.selectedList.values[i]->primary_class_id,
                                    local.selectedList.values[i]->secondary_class_id, action, 0) & 0xFF;
        first_actor = local.selectedList.values[i];
        objectTime = first_actor->scheduled_time;
        if (objectTime < time)
            objectTime = time;
        first_actor->scheduled_time = objectTime;
        contextSelected = *(int *)&g_battle_command_stream->field_825[3];
        {
            int publication = contextSelected;
            if ((u32)contextSelected < (u32)objectTime)
                publication = objectTime;
            first_actor->scheduled_time = publication;
            func_0021D200(0x1C, publication, first_actor);
        }
        first_actor->actions_used++;
        contextSelected = first_actor->scheduled_time;
        time = contextSelected;
        local.tail.fields.selectedTimes[i] = time;
        if (func_0020BFE4() != 0)
            func_0021D2C0(0xB, time, local.selectedList.values[i], 0xFF, action, rawResult, actionResult);
        else
            func_0021D2C0(0xB, time, local.selectedList.values[i], 0, action, rawResult, 0);
        func_0021D230(0x3E, time, local.selectedList.values[i], local.raw[i]);
    }
    g_battle_command_stream->group++;
    ++time;
    if (local.descriptor.header[8] != 8 && local.descriptor.header[8] != 9 &&
        local.descriptor.header[8] != 10) {
        if (producer >= 47)
            suppress = 1;
        else if (producer >= 20) {
            battle_target_to_formation_pos(producer, &local.tail.fields.out2, &local.tail.fields.out3);
            first_actor = battle_roster_find_actor_at_position(local.tail.fields.out2, local.tail.fields.out3);
            if (battle_actor_is_absent_or_has_flag_0(first_actor) != 0)
                suppress = 1;
        }
    }
    for (i = 0; i < local.descriptor.count; ++i) {
        special = 0;
        idOffset = i * 4;
        /* The actual ID address, then the later secondary result, share a word. */
        secondary = idOffset + (int)&local;
        object = battle_roster_lookup_actor(((int *)secondary)[14]);
        if (object == 0)
            continue;
        if (battle_actor_is_absent_or_has_flag_0(object) != 0) {
            deletionIndex = i;
            if (deletionIndex < local.descriptor.count - 1) {
                copyWord = secondary;
                do {
                    ((int *)copyWord)[14] = local.descriptor.ids[deletionIndex + 1];
                    local.descriptor.halfwords[deletionIndex] = local.descriptor.halfwords[deletionIndex + 1];
                    local.descriptor.bytes[deletionIndex] = local.descriptor.bytes[deletionIndex + 1];
                    local.descriptor.values[deletionIndex] = local.descriptor.values[deletionIndex + 1];
                    ++deletionIndex;
                    copyWord += 4;
                } while (deletionIndex < local.descriptor.count - 1);
            }
            --i;
            --local.descriptor.count;
            continue;
        }
        initialThreshold = battle_compute_evasion_power((BattleRosterRecord *)object);
        /* The real halfword address stays live through the three random calls. */
        halfAddress = i * 2;
        halfAddress += (int)&local;
        threshold = battle_compute_hit_chance((BattleRosterRecord *)local.selectedList.values[0], (BattleRosterRecord *)object, 
                                  ((u16 *)halfAddress)[48],  initialThreshold);
        mainFirst = rand();
        mainSecond = rand();
        third = rand();
        mainMix = ((mainFirst << 18) & 0x0C000000U) | (mainSecond << 15) | third;
        value = ((s16 *)halfAddress)[68];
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
            primary = func_002379AC(local.descriptor.header[1], object);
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
                secondary = func_002379AC(local.tail.fields.modifier, object);
        }
        local.descriptor.secondary[i] = secondary;
        if (local.descriptor.header[1] == 1) {
            if (primary != 0) {
                func_0022A7B8(object, 0, time + local.tail.words[0], value, narrowed, 0);
                mode = -1;
                if (g_battle_action_table[rawInput].bytes[1] == 10)
                    mode = 1;
                else if (g_battle_action_table[rawInput].bytes[1] == 2)
                    mode = 2;
                if (mode != -1) {
                    repeatedDescriptor = &local.descriptor;
                    /* The real counter initialization follows the index here
                     * to preserve KMC scheduling before delay-slot filling. */
                    for (repeatedIndex = i, repeated = 0; repeatedIndex < local.descriptor.count; ++repeatedIndex)
                        repeated += repeatedDescriptor->ids[i] == repeatedDescriptor->ids[repeatedIndex];
                    if ((repeated ^ 1) == 0)
                        special = battle_find_triggered_class_change((BattleRosterRecord *)object,  mode);
                }
                if (special != 0 && battle_actor_is_absent_or_has_flag_0(object) == 0 && battle_actor_has_flag_1(object) == 0) {
                    func_0021D334(0x1F, time + local.tail.words[0], object, 13,
                        value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group, (u8)special);
                    battle_roster_change_actor_secondary_class(object, special);
                } else {
                    if (secondary != 0)
                        func_0022B06C(object, &local.tail.fields.modifier);
                    else
                        local.tail.fields.modifier = 0;
                    func_0021D334(0x1F, time + local.tail.words[0], object, 0,
                        value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group,
                        local.tail.fields.modifier);
                    object->scheduled_time = time + local.tail.words[0];
                }
            } else {
                value /= 2;
                if (value <= 0)
                    value = 1;
                if (value >= 10000)
                    value = 9999;
                func_0021D334(0x1F, time + local.tail.words[0], object, 1,
                    value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group, 0);
                func_0022A7B8(object, 0, time + local.tail.words[0], value, narrowed, 0);
                object->scheduled_time = time + local.tail.words[0];
            }
            if (battle_actor_is_absent_or_has_flag_0(object) != 0 && battle_actor_is_side_zero(local.selectedList.values[0]) != 0) {
                for (transferIndex = 0; transferIndex < selectedCount; ++transferIndex) {
                    k = battle_compute_alignment_delta((BattleRosterRecord *)local.selectedList.values[transferIndex], (BattleRosterRecord *)object);
                    if (k != 0) {
                        local.selectedList.values[transferIndex]->alignment += k;
                        func_0021D230(0x3F, local.tail.fields.selectedTimes[transferIndex], local.selectedList.values[transferIndex], k);
                    }
                }
            }
        } else if (local.descriptor.header[1] == 2) {
            k = func_0020D4C8(object, value);
            object->hp += k;
            if (secondary != 0)
                func_0022B06C(object, &local.tail.fields.modifier);
            else
                local.tail.fields.modifier = 0;
            func_0021D334(0x1F, time + local.tail.words[0], object, 2,
                value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 8) {
            if (primary != 0) {
                object->battle_flags |= 8;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                func_0021D334(0x1F, time + local.tail.words[0], object, 3,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            } else {
                func_0021D334(0x1F, time + local.tail.words[0], object, 6,
                    0, 0, narrowed, g_battle_command_stream->group, 0);
            }
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 10) {
            if (primary != 0) {
                object->battle_flags |= 16;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                func_0021D334(0x1F, time + local.tail.words[0], object, 7,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            } else {
                func_0021D334(0x1F, time + local.tail.words[0], object, 6,
                    0, 0, narrowed, g_battle_command_stream->group, 0);
            }
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 4) {
            if (primary != 0) {
                object->battle_flags |= 4;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                func_0021D334(0x1F, time + local.tail.words[0], object, 4,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            } else {
                func_0021D334(0x1F, time + local.tail.words[0], object, 6,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            }
            object->scheduled_time = time + local.tail.words[0];
        }
        if (maximum < object->scheduled_time)
            maximum = object->scheduled_time;
    }
    --time;
    outputCount = 0;
    for (i = 0; i < selectedCount; ++i)
        local.tail.fields.selectedIds[i] = battle_roster_find_actor_index(local.selectedList.values[i]);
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
    func_0021D2C0(0x16, time + local.tail.words[0], 0, rawResult,
        (int)local.tail.fields.selectedIds, (int)local.tail.fields.ids, (int)local.tail.fields.flags);
    if (maximum < time + local.tail.words[0])
        maximum = time + local.tail.words[0];
    for (i = 0; i < selectedCount; ++i) {
        local.selectedList.values[i]->field84 = local.tail.words[0];
        if (duration >= maximum - time - local.tail.words[0])
            local.selectedList.values[i]->field88 = duration;
        else
            local.selectedList.values[i]->field88 = maximum - time - local.tail.words[0];
        local.selectedList.values[i]->field8C = 0;
        local.selectedList.values[i]->scheduled_time = time + local.tail.words[0] + local.selectedList.values[i]->field88;
        if ((u32)*outTime < (u32)local.selectedList.values[i]->scheduled_time)
            *outTime = local.selectedList.values[i]->scheduled_time;
    }
    *outTime += 0x200;
    *(int *)&g_battle_command_stream->field_825[3] = *outTime;
    func_0021D230(0x20, *outTime, 0, g_battle_command_stream->group);
    return 1;
}
