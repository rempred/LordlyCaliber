#include "game/battle_callbacks.h"
#include "game/battle_clash.h"
#include "game/battle_scene_steps.h"
#include "game/battle_effect_updates.h"
#include "game/battle_roster_replacement.h"
#include "common/bcopy.h"
#include "game/battle_predicates.h"
#include "game/battle_scene.h"
#include "game/battle_record_flag.h"
#include "game/battle_panel_record.h"

/* Private whole-owner reconstruction. A matching command stays in the loop;
 * mismatch counters form the separate final branch.
 * ROM 21EBBC..2213DC includes the 988-byte continuation.
 * Unresolved command fields keep their offset names. */
#include "game/class_field_lookups.h"
#include "game/character_record.h"

typedef struct Func001F0E64Record {
    int field_00;
    u16 field_04;
    short field_06;
    u16 field_08, field_0A, field_0C, field_0E, field_10;
    u8 field_12[16], field_22[16], field_32[20];
    u8 field_46, field_47, field_48;
} Func001F0E64Record;

/* Identical to the accepted anonymous state type in func_001F197C.c. */
typedef struct {
    int field00;
    u16 field04;
    s16 field06, field08, field0A, field0C, field0E, field10;
    u8 field12[16];
    s8 field22[16];
    u8 field32[4], field36[4], field3A[4], field3E[4], field42[4];
    u8 field46, field47;
} Func001F197CState;

typedef union TerminalCommandPose {
    Panel1F panel;
    struct { Func001F0E64Record record; u8 tail4C[4]; } view;
    struct { Func001F197CState state; u8 tail48[8]; } calculation;
    u32 words[20];
} TerminalCommandPose;

typedef struct TerminalCommandPayload { u8 bytes[8]; } TerminalCommandPayload;
typedef struct TerminalCommandRecord TerminalCommandRecord;
typedef struct TerminalCommandChild {
    void *word00;
    int scaledX, scaledY, scaledZ;
    u8 gap10[8];
    void *word18;
    s16 currentX, currentY, currentZ;
    u8 gap22[6];
    s16 startX, startY, startZ;
    s16 half2E, half30, half32;
    s16 value34;
    TerminalCommandPayload payload;
    u8 gap3E[2];
    TerminalCommandRecord *owner;
    TerminalCommandPose pose;
    int phase;
} TerminalCommandChild;

struct TerminalCommandRecord {
    TerminalCommandChild *primary_children[3], *secondary_children[3], *extra18, *extra1C;
    u16 hp, max_hp;
    u8 gap24[12];
    u8 luck, level, experience, element, alignment, byte35;
    u16 equipment_slot_0, equipment_slot_1, equipment_slot_2, equipment_slot_3;
    u8 gap3E[2];
    u32 battle_flags;
    int word44;
    BattleRosterClassWord primary_class_id, secondary_class_id;
    int body_resource_key, formation_column, formation_row;
    int world_x, world_y, world_z, word68, actions_used, action_limit, word74;
    int word78, word7C;
    u8 gap80[24];
    int word98, word9C, wordA0;
    u8 byteA4, byteA5, byteA6, byteA7, byteA8, byteA9, byteAA, byteAB;
    int wordsAC[9];
    u8 byteD0, byteD1, bytesD2[12], bytesDE[12], bytesEA[12], member_index, byteF7;
};

typedef struct TerminalCommandVector { float x, y, z; } TerminalCommandVector;
typedef struct TerminalMotionState TerminalMotionState;
typedef struct TerminalMotionActor TerminalMotionActor;
typedef struct TerminalCopyState TerminalCopyState;

extern int D_801CE8C4;
extern u8 *D_801D0738;
extern u8 D_8021FEE0[];
extern u8 D_800EB290[];
extern u16 D_801CEF14, D_801CEF16;
extern u16 D_80196A70;
extern u8 D_801971F2[];
extern u8 D_801CEAAC, D_801CEAAD, D_801CEAAE, D_801CEAA9;

/* The retained ROM copy routine is source-first. */
extern void func_80093380(void *, u32);
extern float vec3_distance(TerminalCommandVector *, TerminalCommandVector *);
extern void character_delete_record(u8, u8);
extern char *attack_get_name(int);
extern void event_flag_set(int, int);
extern void story_event_free_programs(void), story_event_reload_programs(void);
/* Director2069 binds the compatible return view to a future combined source
 * correction; accepted 4813C remains void until that integration. */
extern int func_0004813C(int);
extern void func_001F0E64(Func001F0E64Record *, u32);
extern void func_001F0F90(void *), battle_scene_remove_secondary_node(void *);
extern int func_001F197C(void *, Func001F197CState *, int *);
extern void battle_show_attack_name_panel(void *, int);
extern void func_001F3078(int);
extern void func_001FF868(s16, s16, s16, s16, u8);
extern u8 battle_effect_id_to_attack_id(unsigned int), battle_art_get_class_response_byte(int, int);
extern u8 battle_art_get_source_distance_adjustment(int, int), battle_art_get_target_distance_adjustment(int, int);
extern void func_00208DC8(void *, int), battle_dispatch_state_selector(int);
extern int battle_formation_column_to_world_z(int), battle_formation_row_to_world_x(int);
extern int battle_get_clash_flag_08(void), battle_get_session_flags(void), func_0020BFE4(void);
extern int battle_actor_is_side_one(void *), battle_actor_is_side_zero(void *);
extern void *battle_roster_lookup_actor(u32);
extern void func_0020C4B8(int, int, int, int *, int *);
extern u8 battle_formation_row_to_rank(int);
extern int battle_count_soldiers_from_hp(int, int), battle_actor_limit_hp_gain(void *, int);
extern int battle_roster_find_actor_index(void *), battle_roster_either_side_has_no_eligible_actors(void);
extern void func_0020FA04(void *, int), func_002158E4(void);
extern void battle_actor_sync_from_player_record(void *), battle_actor_write_back_record(void *);
extern u32 battle_command_next_offset(u32);
extern void battle_actor_increase_stat_modifier(void *), battle_actor_decrease_stat_modifier(void *), func_0021D7CC(void *);
extern void func_0021D7F0(TerminalMotionState *, int, int);
extern void func_0021DCA4(TerminalMotionState *, BattleRosterRecord *);
extern void func_0021E070(TerminalMotionState *, TerminalMotionActor *);
extern void func_0021E2C4(TerminalMotionState *, float, float, u8);
extern void func_0021E50C(TerminalMotionState *);
extern void func_0021E99C(TerminalCopyState *, TerminalCopyState *);
extern void func_0022EF50(void *), func_0025FC94(int, u8 *, u8 *, u8 *);
extern void func_0025FD90(s16, s16 *, s16 *);

#define BYTE_AT(base, offset) (((u8 *)(base))[offset])
#define WORD_AT(base, offset) (*(u32 *)((u8 *)(base) + (offset)))
#define SHORT_AT(base, offset) (*(u16 *)((u8 *)(base) + (offset)))
#define POSE(child) (&(child)->pose.view.record)
#define SELECTED_CHILDREN() \
    for (i = 0; i < 3u; i++) \
        if (((record->byteA5 >> i) & 1) != 0 && record->primary_children[i] != 0)
#define COPY_TRIPLE(child, selector) \
    (child)->half2E = D_801D0738[(selector) * 3]; \
    (child)->half30 = D_801D0738[(selector) * 3 + 1]; \
    (child)->half32 = D_801D0738[(selector) * 3 + 2]
#define ACCOUNT_VALUE() \
    if (battle_actor_is_side_zero(record) != 0) func_0021AE6C(0.0f, value); \
    if (battle_actor_is_side_zero(record) != 0) g_battle_scene_context->side0_score += value; \
    else g_battle_scene_context->side1_score += value
#define CLEAR_PAIRS() \
    SELECTED_CHILDREN() { \
        func_001F0F90(record->primary_children[i]); \
        battle_scene_remove_secondary_node(record->secondary_children[i]); \
        record->primary_children[i]->word18 = 0; \
        record->secondary_children[i]->word18 = 0; \
        record->primary_children[i] = 0; record->secondary_children[i] = 0; \
    }

/* Give each command its own inline expansion before the compiler
 * merges equivalent extra-record updates in its late jump pass. */
static inline void update_extras(TerminalCommandRecord *record)
{
    TerminalCommandChild *child;
    int selector;
    child = record->extra18;
    if (child != 0) {
        selector = (s16)child->pose.view.record.field_04;
        if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
            func_001F0E64(POSE(child), (u32)selector + 2);
    }
    {
        TerminalCommandChild *second = record->extra1C;
        if (second != 0) {
            selector = (s16)second->pose.view.record.field_04;
            if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
                func_001F0E64(POSE(second), (u32)selector + 2);
        }
    }
}

void func_0021EBBC(void)
{
    s16 interpolationOutput[4];
    s16 interpolationInput[9];
    TerminalCommandVector firstVector, secondVector;
    BattleRosterRecord firstCopy, secondCopy;
    struct { int x, y; } firstOutput;
    TerminalCommandPose copiedPose;
    int secondOutputX, secondOutputY;
    int exitFlag;
    TerminalCommandRecord *record;
    BattleCommandStream *waitStream;
    u8 *command;
    int raw;
    u32 waitLimit;
    int i;

    exitFlag = 0;
    for (;;) {
        command = (u8 *)g_battle_command_stream + (g_battle_command_stream->cursor + 0x10u);
        waitLimit = command[1];
        raw = command[0];
        if (((u8 *)g_battle_command_stream + g_battle_command_stream->cursor)[0x12] == g_battle_command_stream->elapsed) {
        g_battle_command_stream->elapsed = 0;
        switch (raw) {
        case 0x41: /* 21EC4C */
            D_801CE8C4 = 0;
            exitFlag = 1;
            goto exit_checks;
        case 0x40: /* 21EC60 -> 21F268 */
            waitStream = g_battle_command_stream;
            goto wait_command;
        case 0x16: { /* 21EC6C */
            u8 *firstEnd, *secondEnd, *scan;
            int slot;
            TerminalCommandRecord *source;
            int firstSide, mode, flag;
            u32 childIndex;
            firstEnd = command + 5;
            while (*firstEnd != 255) firstEnd++;
            secondEnd = firstEnd + 1;
            while (*secondEnd != 255) secondEnd++;
            g_battle_command_stream->field_821 = command[5];
            g_battle_command_stream->field_822 = 1;
            g_battle_command_stream->mode = command[4];
            source = battle_roster_lookup_actor(g_battle_command_stream->field_821);
            memcpy(command + 5, source->bytesD2, 12);
            memcpy(firstEnd + 1, source->bytesDE, 12);
            memcpy(secondEnd + 1, source->bytesEA, 12);
            if ((u32)(g_battle_command_stream->mode - 0x2F) < 4u) {
                int count = 1;
                u32 sourceIndex;
                for (sourceIndex = 0; sourceIndex < 20u; sourceIndex++) {
                    TerminalCommandRecord *other;
                    other = battle_roster_lookup_actor(sourceIndex);
                    if (battle_actor_is_absent_or_has_flag_0(other) != 0 || other == source) continue;
                    firstSide = battle_actor_is_side_zero(other);
                    if (firstSide == battle_actor_is_side_zero(source)) {
                        source->bytesD2[count] = battle_roster_find_actor_index(other);
                        count++;
                    }
                }
                /* This unsigned identity equals count. It retains a real
                 * firstEnd reference until the compiler folds the expression. */
                source->bytesD2[
                    ((u32)count | (u32)firstEnd) & (u32)count] = 255;
            }
            if (source->bytesDE[0] == 255) {
                source->bytesDE[0] = battle_actor_is_side_zero(source) ? 0x18 : 0x2A;
                source->bytesDE[1] = 255;
            }
            func_0025FC94(command[4], source->bytesD2, source->bytesDE, source->bytesEA);
            g_battle_command_stream->remaining = 0;
            firstEnd++;
            for (;;) {
                if (*firstEnd != 255) {
                    if (*firstEnd < 20) g_battle_command_stream->remaining++;
                    firstEnd++;
                } else {
                    break;
                }
            }
            switch (g_battle_command_stream->mode) {
            case 0x61:
            case 0x66:
            case 0x6B:
                g_battle_command_stream->remaining++;
                break;
            default:
                break;
            }
            g_battle_command_stream->group++;
            for (i = 0; i < 20u; i++) {
                    TerminalCommandRecord *other;
                other = battle_roster_lookup_actor(i);
                if (battle_actor_is_absent_or_has_flag_0(other) == 0) {
                    other->byteD0 = 0; other->byteD1 = 0;
                }
            }
            if (func_0020BFE4() != 0) {
                for (i = 0, flag = 0; i < 20u; i++, flag = 0) {
                    TerminalCommandRecord *other;
                    TerminalCommandChild *child;
                    other = battle_roster_lookup_actor(i);
                    if (battle_actor_is_side_zero(other) != 0) {
                        int skipMode;
                        mode = g_battle_command_stream->mode;
                        skipMode = ((mode == 7) | (mode == 15)) ||
                            ((mode == 23) | (mode == 31)) ||
                            ((mode == 38) | (mode == 46));
                        if (skipMode != 0) continue;
                    }
                    if (battle_actor_is_absent_or_has_flag_0(other) != 0) continue;
                    if (source->primary_class_id.word == 0x87 && battle_actor_has_flag_12(other) != 0) flag = 1;
                    for (slot = 0; source->bytesD2[slot] != 255; slot++)
                        if (source->bytesD2[slot] == i) { flag = 1; break; }
                    for (slot = 0; source->bytesDE[slot] != 255; slot++)
                        if (source->bytesDE[slot] == i) { flag = 2; break; }
                    for (childIndex = 0; childIndex < 3u; childIndex++) {
                        TerminalCommandPayload *payload;
                        child = other->primary_children[childIndex];
                        if (child == 0) continue;
                        payload = &child->payload;
                        interpolationInput[0] = child->payload.bytes[1];
                        interpolationInput[1] = child->payload.bytes[2];
                        interpolationInput[2] = child->payload.bytes[3];
                        interpolationInput[3] = child->payload.bytes[4];
                        interpolationInput[5] = child->payload.bytes[5];
                        interpolationInput[6] = child->payload.bytes[6];
                        interpolationInput[7] = child->payload.bytes[7];
                        /* Input [4]/[8] are not initialized by this caller. */
                        func_0025FD90(payload->bytes[0], interpolationInput, interpolationOutput);
                        child->payload.bytes[5] = (u16)interpolationOutput[0];
                        child->payload.bytes[6] = (u16)interpolationOutput[1];
                        child->payload.bytes[7] = (u16)interpolationOutput[2];
                        if (flag != 0) {
                            child->payload.bytes[4] = 255;
                            child->payload.bytes[3] = 255;
                            child->payload.bytes[2] = 255;
                        } else {
                            int payloadOffset;
                            payloadOffset = g_battle_command_stream->mode * 3;
                            child->payload.bytes[2] = D_8021FEE0[payloadOffset];
                            payloadOffset = g_battle_command_stream->mode * 3;
                            child->payload.bytes[3] = D_8021FEE0[payloadOffset + 1];
                            payloadOffset = g_battle_command_stream->mode * 3;
                            child->payload.bytes[4] = D_8021FEE0[payloadOffset + 2];
                        }
                        payload->bytes[0] = 0;
                        payload->bytes[1] = 10;
                    }
                    if (other->extra18 != 0) other->extra18->payload = other->primary_children[0]->payload;
                    if (other->extra1C != 0) other->extra1C->payload = other->primary_children[0]->payload;
                }
            }
            goto advance_command;
        }
        case 0x17: { /* 21F174 */
            TerminalCommandRecord *source = battle_roster_lookup_actor(command[5]);
            memcpy(command + 5, source->bytesD2, 12);
            memcpy(command + 7, source->bytesDE, 12);
            func_0025FC94(command[3], source->bytesD2, source->bytesDE, 0);
            goto advance_command;
        }
        case 0x20: /* 21F1C4 */
            if (g_battle_command_stream->field_822 != 0) goto exit_checks;
            goto advance_command;
        case 0x1E:
        case 0x38:
            goto advance_command;
        default:
            break;
        }

        record = battle_roster_lookup_actor(command[3]);
        waitLimit = command[1];
        if (record != 0) {
            if (raw != 0x33) {
            record->byteA5 = command[4]; record->byteA6 = command[5];
            record->byteA7 = command[6]; record->byteA8 = command[7];
            record->byteA9 = command[8]; record->byteAA = command[9];
            }
        }
        switch (raw) {
        case 0x1C: /* 21F254 */
            record->actions_used = (u32)record->actions_used + 1u;
            waitStream = g_battle_command_stream;
wait_command:
            if (waitStream->wait_limit < waitLimit) waitStream->wait_limit = waitLimit;
            break;
        case 1: { /* 21F280: all three slots, no mask/null guard */
            u32 index;
            for (index = 0; index < 3u; index++) battle_pose_reset_state(&record->primary_children[index]->pose.panel, 0);
            break;
        }
        case 2: { /* 21F2B4 */
            TerminalCommandChild *child;
            TerminalCommandRecord *target;
            u8 sourceAdjustment, targetAdjustment;
            int adjustment, currentX;
            float distance, shortened, xIncrement, zIncrement;
            SELECTED_CHILDREN() {
                record->word68 = record->byteA6;
                target = battle_roster_lookup_actor(record->byteA6);
                child = record->primary_children[i];
                sourceAdjustment = battle_art_get_source_distance_adjustment(child->owner->primary_class_id.word, child->owner->secondary_class_id.word);
                targetAdjustment = battle_art_get_target_distance_adjustment(target->primary_class_id.word, target->secondary_class_id.word);
                firstVector.x = child->currentX; firstVector.y = 0.0f;
                firstVector.z = child->currentZ;
                adjustment = (int)sourceAdjustment + (int)targetAdjustment;
                secondVector.x = battle_formation_row_to_world_x(target->formation_row); secondVector.y = 0.0f;
                secondVector.z = battle_formation_column_to_world_z(target->formation_column);
                distance = vec3_distance(&firstVector, &secondVector);
                currentX = child->currentX;
                shortened = distance - (float)adjustment;
                xIncrement = shortened * (float)(int)((u32)target->world_x - currentX) / distance;
                zIncrement = shortened * (float)(int)((u32)target->world_z - child->currentZ) / distance;
                func_0021D7F0((TerminalMotionState *)child,
                    (int)((float)currentX + xIncrement),
                    (int)((float)child->currentZ + zIncrement));
                func_001F0E64(POSE(record->primary_children[i]), record->byteA7);
            }
            record->word74 = 2;
            break;
        }
        case 3: /* 21F440 */
            SELECTED_CHILDREN() {
                TerminalCommandRecord *target;
                record->word68 = record->byteA6;
                target = battle_roster_lookup_actor(record->byteA6);
                func_0021E070((TerminalMotionState *)record->primary_children[i], (TerminalMotionActor *)target);
                func_001F0E64(POSE(record->primary_children[i]), record->byteA7);
            }
            record->word74 = 2;
            break;
        case 4: { /* 21F4AC */
            TerminalCommandChild *child;
            TerminalCommandRecord *target;
            int deltaX, deltaZ, x, z, travel;
            SELECTED_CHILDREN() {
                record->word68 = record->byteA6;
                target = battle_roster_lookup_actor(record->byteA6);
                child = record->primary_children[i];
                deltaX = (u32)target->world_x - child->owner->world_x;
                if (deltaX <= 0) deltaX = (u32)child->owner->world_x - target->world_x;
                deltaZ = (u32)target->world_z - child->owner->world_z;
                if (deltaZ <= 0) deltaZ = (u32)child->owner->world_z - target->world_z;
                x = battle_formation_row_to_world_x(battle_actor_is_side_zero(child->owner) ? 5 : 3);
                if ((int)((u32)x - child->owner->world_x) > 0) {
                    travel = (u32)x - child->owner->world_x;
                } else {
                    travel = (u32)child->owner->world_x - x;
                }
                /* KMC barrier: preserves quotient scheduling and following load allocation. */
                do {
                    z = (int)((u32)deltaZ * travel) / deltaX;
                } while (0);
                {
                    int ownerZ = child->owner->world_z;
                    z = target->formation_column < child->owner->formation_column
                        ? (u32)ownerZ - z : (u32)z + ownerZ;
                }
                func_0021D7F0((TerminalMotionState *)child, x, z);
                func_001F0E64(POSE(record->primary_children[i]), record->byteA7);
            }
            record->word74 = 2;
            break;
        }
        case 5: /* 21F5E0 */
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), record->byteA6);
            record->word74 = 5;
            break;
        case 6: /* 21F630 */
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), record->byteA6);
            record->word74 = 6;
            if (func_0020BFE4() == 0) {
                memcpy(record, &firstCopy, 248);
                func_0022EF50(&firstCopy);
                battle_effect_spawn(record, 14, (int)firstCopy.action_id);
            }
            break;
        case 7: /* 21F6AC */
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), record->byteA6);
            record->word74 = 6;
            if (func_0020BFE4() == 0) {
                memcpy(record, &secondCopy, 248);
                func_0022EF50(&secondCopy);
                battle_effect_spawn(record, 14, (int)secondCopy.action_id);
            }
            break;
        case 0x21: { /* 21F734 */
            TerminalCommandRecord *target = battle_roster_lookup_actor(record->byteA7);
            func_0021DCA4((TerminalMotionState *)record->primary_children[0], (BattleRosterRecord *)target);
            func_001F0E64(POSE(record->primary_children[0]), record->byteA6);
            record->word74 = 0x21;
            break;
        }
        case 8: /* 21F764 */
            SELECTED_CHILDREN() {
                func_0021E50C((TerminalMotionState *)record->primary_children[i]);
                func_001F0E64(POSE(record->primary_children[i]), record->byteA6);
            }
            record->word68 = -1; record->word74 = 8;
            break;
        case 9: /* 21F7C4 */
            SELECTED_CHILDREN() {
                func_001F0E64(POSE(record->primary_children[i]), record->byteA6);
                func_0021E99C((TerminalCopyState *)record->primary_children[i], (TerminalCopyState *)record->secondary_children[i]);
            }
            record->word74 = 1;
            break;
        case 10: /* 21F81C */
            SELECTED_CHILDREN() {
                func_0021E50C((TerminalMotionState *)record->primary_children[i]);
                func_001F0E64(POSE(record->primary_children[i]), record->byteA6);
                record->primary_children[i]->phase = record->byteA7;
            }
            record->word68 = -1; record->word74 = 10;
            break;
        case 11: { /* 21F888 */
            char *effect;
            int side;
            if (record->byteA8 != 0)
                SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), record->byteA8);
            if (func_0020BFE4() == 0)
                battle_effect_spawn(record, 14, battle_effect_id_to_attack_id(record->byteA7) & 255);
            effect = attack_get_name(battle_effect_id_to_attack_id(record->byteA7) & 255);
            side = battle_actor_is_side_zero(record);
            battle_show_attack_name_panel(effect, side);
            break;
        }
        case 12: { /* 21F934 */
            int value = (record->byteA6 << 8) + record->byteA7;
            record->wordA0 = 10;
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                if (battle_actor_has_flag_1(record) == 0) {
                    func_001F0E64(POSE(child), 17);
                } else {
                    child->phase = 0;
                }
                COPY_TRIPLE(child, record->byteA8);
            }
            if (value != 65535) {
                battle_effect_spawn(record, 1, value);
                if (value >= record->hp) { value = record->hp; record->hp = 0; }
                else record->hp -= value;
                ACCOUNT_VALUE();
            }
            if (battle_actor_has_flag_1(record) != 0)
                func_00208DC8(D_800EB290, record->word98 < 160 ? D_801CEF14 : D_801CEF16);
            record->word74 = 12;
            break;
        }
        case 0x32: { /* 21FAD8: distinct body and coordinate outputs */
            int value = (record->byteA6 << 8) + record->byteA7;
            record->wordA0 = 10;
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                if (battle_actor_has_flag_1(record) == 0) {
                    func_001F0E64(POSE(child), 17);
                } else {
                    child->phase = 0;
                }
                COPY_TRIPLE(child, record->byteA8);
            }
            firstOutput.x = battle_actor_is_side_zero(record) ? (u32)record->world_x + 38 : (u32)record->world_x - 38;
            func_0020C4B8(firstOutput.x, record->world_y, record->world_z, &firstOutput.x, &firstOutput.y);
            {
                int x = firstOutput.x, y = firstOutput.y;
                record->word98 = x;
                record->word9C = y;
            }
            if (value != 65535) {
                battle_effect_spawn(record, 1, value);
                if (value >= record->hp) { value = record->hp; record->hp = 0; }
                else record->hp -= value;
                ACCOUNT_VALUE();
            }
            if (battle_actor_has_flag_1(record) != 0)
                func_00208DC8(D_800EB290, record->word98 < 160 ? D_801CEF14 : D_801CEF16);
            record->word74 = 0x32;
            break;
        }
        case 0x2D: /* 21FCD0 */
            SELECTED_CHILDREN() record->primary_children[i]->phase = 0;
            record->word74 = 0x2D;
            func_00208DC8(D_800EB290, record->word98 < 160 ? D_801CEF14 : D_801CEF16);
            break;
        case 13: /* 21FD44 */
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 18);
            record->word74 = 1;
            break;
        case 14: /* 21FD90 */
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                u32 absent = (battle_art_get_class_response_byte(record->primary_class_id.word, record->secondary_class_id.word) & 255) == 0;
                func_001F0E64(POSE(child), ((0u - absent) & 23) | 21);
            }
            battle_effect_spawn(record, 3, 0);
            break;
        case 15: /* 21FDF8 */
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                func_001F0E64(POSE(child), (battle_art_get_class_response_byte(record->primary_class_id.word, record->secondary_class_id.word) & 255) ? 22 : 24);
            }
            record->word74 = 1;
            break;
        case 16: { /* 21FE5C */
            int value = (record->byteA6 << 8) + record->byteA7;
            record->wordA0 = 10;
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                func_001F0E64(POSE(child), 25);
                COPY_TRIPLE(child, record->byteA8);
            }
            battle_effect_spawn(record, 7, value);
            if (value >= record->hp) { value = record->hp; record->hp = 0; }
            else record->hp -= value;
            ACCOUNT_VALUE();
            break;
        }
        case 17: /* 21FF9C */
            record->wordA0 = 10;
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                func_001F0E64(POSE(child), 25);
                COPY_TRIPLE(child, record->byteA6);
            }
            battle_effect_spawn(record, 13, 0);
            break;
        case 18: /* 220044 */
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 26);
            record->word74 = 1;
            break;
        case 19:
        case 0x30: { /* 220090 */
            int divisor;
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                func_001F0E64(POSE(child), 29);
                copiedPose = child->pose; /* complete 80-byte 44..94 extent */
                divisor = func_001F197C(record, &copiedPose.calculation.state, 0);
                if (divisor == 0) divisor = 1;
                child->phase = 255 / divisor;
            }
            record->word74 = 19;
            if (battle_actor_secondary_class_is_one(record) == 0 || battle_count_soldiers_from_hp(record->hp, record->max_hp) == 0) {
                TerminalCommandChild *child;
                int selector;
                child = record->extra18;
                if (child != 0) {
                    selector = (s16)child->pose.view.record.field_04;
                    if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
                        func_001F0E64(POSE(child), (u32)selector + 2);
                }
                child = record->extra1C;
                if (child != 0) {
                    selector = (s16)child->pose.view.record.field_04;
                    if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
                        func_001F0E64(POSE(child), (u32)selector + 2);
                }
            }
            if (raw == 0x30) battle_effect_spawn(record, 18, 0);
            break;
        }
        case 20:
        case 0x31: { /* 2201F8 */
            int count, side, event, key;
            u32 lookupIndex;
            u8 *scan, *end;
            CLEAR_PAIRS();
            record->hp = 0;
            record->battle_flags = (record->battle_flags & ~0x3Eu) | 1;
            if (raw != 0x31 || battle_get_clash_flag_08() != 0 || battle_get_session_flags() != 0) break;
            if (battle_actor_is_side_zero(record) != 0) {
                u16 *counter = &D_80196A70;
                int counterValue = *counter + 1;
                if (counterValue >= 10000) counterValue = 9999;
                *counter = counterValue;
            } else {
                BattleSceneContext *state = g_battle_scene_context;
                int counterIndex = state->field_608D;
                state->field_608D = counterIndex + 1;
                ((u8 *)state)[0x608E + counterIndex] = record->level;
            }
            switch (record->primary_class_id.word) {
            case 0x58: event = 0xA4; break;
            case 0x5A: event = 0xA5; break;
            case 0x59: event = 0xA6; break;
            case 0x5B: event = 0xA7; break;
            case 0x5C: event = 0xA8; break;
            default: goto after_record_dispatch;
            }
            event_flag_set(event, 1);
after_record_dispatch:
            character_delete_record(battle_actor_is_side_one(record) & 255, record->member_index);
            side = battle_actor_is_side_zero(record);
            /* Keep the common reset separate from the per-arm write that
             * must precede the selector byte read in this compiler. */
            record->secondary_class_id.word = 0;
            if (side != 0) {
                *(volatile int *)&record->primary_class_id.word = 0;
                count = g_battle_side0_source.squad_index;
                key = record->member_index;
            } else {
                *(volatile int *)&record->primary_class_id.word = 0;
                count = g_battle_side1_source.squad_index;
                key = record->member_index;
            }
            {
                scan = D_801971F2 + count * 25;
                for (lookupIndex = 0; lookupIndex < 5; lookupIndex++) {
                    if (scan[lookupIndex] == key) {
                        scan[lookupIndex] = 0;
                        break;
                    }
                }
            }
            break;
        }
        case 21: /* 2203CC */
            CLEAR_PAIRS();
            record->word74 = 1;
            break;
        case 0x18: { /* 220434 */
            int value = (record->byteA6 << 8) + record->byteA7;
            SELECTED_CHILDREN() record->primary_children[i]->word00 = (void *)func_001F7370;
            record->hp += battle_actor_limit_hp_gain(record, value);
            battle_effect_spawn(record, 2, value);
            break;
        }
        case 0x19: /* 2204B4 */
            SELECTED_CHILDREN() record->primary_children[i]->word00 = (void *)func_001F7148;
            break;
        case 0x1A: /* 2204FC */
            record->wordA0 = 10;
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                if (battle_actor_has_flag_1(record) == 0) func_001F0E64(POSE(child), 32);
                COPY_TRIPLE(child, record->byteA7);
            }
            record->battle_flags |= 8;
            record->word74 = 0x1A;
            battle_effect_spawn(record, 6, 0);
            if (battle_actor_has_flag_1(record) == 0) func_0020FA04(record, 9);
            break;
        case 0x1B: { /* 2205E8 */
            u32 clearedFlags;
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 33);
            clearedFlags = record->battle_flags & ~8u;
            record->word74 = 1;
            record->battle_flags = clearedFlags;
            battle_effect_spawn(record, 11, 0);
            update_extras(record);
            break;
        }
        case 0x23: /* 22065C */
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                child->word00 = (void *)func_001F7584; child->phase = 0;
                func_001F0E64(POSE(child), 38);
            }
            record->battle_flags |= 2; record->word74 = 0x23;
            battle_effect_spawn(record, 4, 0);
            update_extras(record);
            break;
        case 0x24: /* 2206DC */
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                child->word00 = (void *)func_001F7828; child->phase = 0;
                func_001F0E64(POSE(child), 39);
                child->pose.view.record.field_08 = 3;
            }
            record->battle_flags &= ~2u; record->word74 = 0x24;
            battle_effect_spawn(record, 11, 0);
            break;
        case 0x25: /* 220768 */
            SELECTED_CHILDREN() {
                if (battle_actor_has_flag_1(record) == 0 && battle_actor_has_flag_3(record) == 0)
                    func_001F0E64(POSE(record->primary_children[i]), 34);
            }
            record->battle_flags |= 4; record->word74 = 0x25;
            battle_effect_spawn(record, 5, 0);
            if (battle_actor_has_flag_1(record) == 0 && battle_actor_has_flag_3(record) == 0)
                func_0020FA04(record, 5);
            break;
        case 0x26: { /* 220824 */
            u32 clearedFlags;
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 35);
            clearedFlags = record->battle_flags & ~4u;
            record->word74 = 1;
            record->battle_flags = clearedFlags;
            battle_effect_spawn(record, 11, 0);
            update_extras(record);
            break;
        }
        case 0x27: /* 220898 */
            record->battle_flags |= 16;
            func_0021D7CC(record);
            battle_effect_spawn(record, 8, 0);
            if (battle_actor_has_flag_1(record) == 0 && battle_actor_has_flag_3(record) == 0 && battle_actor_has_flag_2(record) == 0)
                func_0020FA04(record, 1);
            break;
        case 0x28: /* 2208FC */
            record->battle_flags &= ~16u;
            func_0021D7CC(record);
            battle_effect_spawn(record, 11, 0);
            update_extras(record);
            break;
        case 0x29: /* 22092C */
            battle_actor_increase_stat_modifier(record);
            battle_effect_spawn(record, 9, 0);
            break;
        case 0x2A: /* 220940 */
            battle_actor_decrease_stat_modifier(record);
            battle_effect_spawn(record, 10, 0);
            break;
        case 0x2B: /* 220960 */
            record->battle_flags &= ~0x3Eu;
            func_0021D7CC(record);
            update_extras(record);
            break;
        case 0x3F: /* 2209E0 */
            record->alignment += record->byteA5;
            break;
        case 0x35: /* 2209F4 */
            record->experience += record->byteA5;
            break;
        case 0x36: /* 220A08 */
            battle_effect_spawn(record, record->byteA5, (record->byteA6 << 8) | record->byteA7);
            break;
        case 0x37: /* 220A2C */
            battle_effect_spawn(record, 12, 0);
            record->experience = 0;
            battle_actor_write_back_record(record);
            /* Write back the battle state before leveling the persistent character. */
            character_apply_level_up(&g_player_character_records[record->member_index].record);
            battle_actor_sync_from_player_record(record);
            break;
        case 0x2E: /* 220A78 */
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                func_001F0E64(POSE(child), 5); child->phase = 10;
            }
            record->word74 = 0x2E;
            break;
        case 0x2F: /* 220AD0 */
            SELECTED_CHILDREN() {
                TerminalCommandChild *child = record->primary_children[i];
                func_001F0E64(POSE(child), 11); child->phase = 10;
            }
            record->word74 = 0x2F;
            break;
        case 0x33: /* 220B28 */
            func_0020C4B8(record->world_x, record->world_y, record->world_z, &secondOutputX, &secondOutputY);
            secondOutputX = (u32)secondOutputX - 160;
            secondOutputY = (u32)secondOutputY - 120;
            func_001FF868((s16)(0u - secondOutputX), (s16)(0u - secondOutputY), 128, 128, 2);
            g_battle_command_stream->field_82D = 24;
            break;
        case 0x34: { /* 220B9C */
            int finalComponent;
            D_801CEAAC = D_801D0738[record->byteA6 * 3];
            D_801CEAAD = D_801D0738[record->byteA6 * 3 + 1];
            finalComponent = D_801D0738[record->byteA6 * 3 + 2];
            D_801CEAA9 = 128;
            D_801CEAAE = finalComponent;
            g_battle_command_stream->field_82C = 4;
            break;
        }
        case 0x1F: { /* 220C18 */
            for (i = 7; i >= 0; i--)
                record->wordsAC[i + 1] = record->wordsAC[i];
            record->wordsAC[1] = g_battle_command_stream->cursor;
            if (record->byteD0 != 0) record->byteD1 = 1;
            record->byteD0++;
            break;
        }
        case 0x1D: /* 220C64 */
            SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), record->byteA6);
            break;
        case 0x39: { /* 220CB0 */
            TerminalCommandRecord *replacement_actor;
            int mode;
            record->battle_flags |= 0x800;
            replacement_actor = battle_roster_init_class_change_replacement(record, record->byteA5, record->byteA6);
            record->primary_children[0]->phase = 8;
            {
                TerminalCommandChild *second = replacement_actor->secondary_children[0];
                TerminalCommandChild *first = replacement_actor->primary_children[0];
                second->value34 = 0;
                first->value34 = 0;
            }
            replacement_actor->primary_children[0]->phase = record->primary_children[0]->phase;
            mode = 0;
            if (battle_actor_has_flag_3(record) != 0) mode = 9;
            else if (battle_actor_has_flag_3(record) == 0 && battle_actor_has_flag_2(record) != 0) mode = 5;
            else if (battle_actor_has_flag_3(record) == 0 && battle_actor_has_flag_2(record) == 0 && battle_actor_has_flag_4(record) != 0) mode = 1;
            mode &= 255;
            if (mode != 0) {
                func_001F0E64(POSE(replacement_actor->primary_children[0]), (s16)record->primary_children[0]->pose.view.record.field_04);
                func_0020FA04(replacement_actor, mode);
            }
            record->word74 = 0x39; replacement_actor->word74 = 1;
            battle_show_class_change_message((BattleRosterRecord *)record, (BattleRosterRecord *)replacement_actor);
            break;
        }
        case 0x3A: { /* 220DC0 */
            int destinationIndex, sourceIndex;
            u8 *persistent_member_bytes;
            destinationIndex = battle_roster_find_actor_index(record);
            sourceIndex = record->byteA5;
            func_001F0F90(record->primary_children[0]); battle_scene_remove_secondary_node(record->secondary_children[0]);
            record->primary_children[0]->word18 = 0; record->secondary_children[0]->word18 = 0;
            record->primary_children[0] = 0; record->secondary_children[0] = 0;
            if (record->extra18 != 0) record->extra18->word18 = 0;
            if (record->extra1C != 0) record->extra1C->word18 = 0;
            memcpy(&g_battle_scene_context->roster[sourceIndex],
                   &g_battle_scene_context->roster[destinationIndex], 248);
            func_80093380(&g_battle_scene_context->roster[sourceIndex], 248);
            {
                TerminalCommandChild *second = record->secondary_children[0];
                TerminalCommandChild *first = record->primary_children[0];
                second->owner = record;
                first->owner = record;
            }
            if (record->extra18 != 0) record->extra18->owner = record;
            if (record->extra1C != 0) record->extra1C->owner = record;
            if (battle_actor_is_side_zero(record) != 0) {
                if (g_battle_side0_source.squad_index < 30) persistent_member_bytes = (u8 *)g_player_character_records + record->member_index * 56;
                else persistent_member_bytes = (u8 *)g_scenario_character_records + record->member_index * 52;
            } else {
                if (g_battle_side1_source.squad_index < 30) persistent_member_bytes = (u8 *)g_player_character_records + record->member_index * 56;
                else persistent_member_bytes = (u8 *)g_scenario_character_records + record->member_index * 52;
            }
            {
                int secondary_class_id;
                persistent_member_bytes[0x11] = record->primary_class_id.word;
                secondary_class_id = record->secondary_class_id.word;
                SHORT_AT(persistent_member_bytes, 0x30) = 0; SHORT_AT(persistent_member_bytes, 0x2E) = 0;
                SHORT_AT(persistent_member_bytes, 0x2C) = 0; SHORT_AT(persistent_member_bytes, 0x2A) = 0;
                persistent_member_bytes[0x12] = secondary_class_id;
            }
            record->equipment_slot_0 = class_get_default_equipment_slot_0(record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
            record->equipment_slot_1 = class_get_default_equipment_slot_1(record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
            record->equipment_slot_2 = class_get_default_equipment_slot_2(record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
            record->equipment_slot_3 = class_get_default_equipment_slot_3(record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
            if (record->battle_flags & 0x800) record->battle_flags &= ~0x800u;
            if (record->battle_flags & 0x2000) record->battle_flags &= ~0x2000u;
            break;
        }
        case 0x3B: /* 220FB0: crosses original physical-part boundary */
            if (record == 0) {
                if (g_battle_command_stream->wait_limit < waitLimit) g_battle_command_stream->wait_limit = waitLimit;
                record = (TerminalCommandRecord *)(&g_battle_scene_context->roster[command[3]]);
                func_00224D18(record, command + 3);
                g_battle_command_stream->resolution_byte |= record->byteA7 ? 2 : 1;
                for (i = 0; i < 3u; i++) {
                    /* Original tests bit 1 for every slot, not bit i. */
                    if (((record->byteA5 >> 1) & 1) != 0 && record->primary_children[i] != 0) {
                        TerminalCommandChild *second, *first;
                        record->primary_children[i]->phase = 17;
                        second = record->secondary_children[i];
                        first = record->primary_children[i];
                        second->value34 = 0;
                        first->value34 = 0;
                    }
                }
                record->word74 = 0x3B; record->byteA6 = 0;
            }
            func_001F3078(battle_actor_is_side_zero(record));
            break;
        case 0x3C: { /* 22108C */
            float x, z;
            x = battle_formation_row_to_world_x((battle_actor_is_side_zero(record) == 0) << 3);
            z = record->world_z;
            SELECTED_CHILDREN() func_0021E2C4((TerminalMotionState *)record->primary_children[i], x, z, 15);
            record->byteA6 = 0; record->word74 = 0x3C;
            break;
        }
        case 0x3D: { /* 221110 */
            TerminalCommandRecord *other;
            CLEAR_PAIRS();
            for (i = 0; i < 20; i++) {
                other = battle_roster_lookup_actor(i);
                if (other != 0 && (other->battle_flags & 0x800)) other->battle_flags &= ~0x800u;
            }
            func_80093380(&g_battle_scene_context->roster[command[3]], 248);
            break;
        }
        case 0x3E: /* 2211D8 */
            record->byteA4 = record->byteA5;
            break;
        default:
            break;
        }
        goto advance_command;
advance_command:
        {
            u32 next = battle_command_next_offset(g_battle_command_stream->cursor);
            g_battle_command_stream->cursor = next;
        }
        } else {
            break;
        }
    }
    g_battle_command_stream->elapsed++;
    g_battle_command_stream->time++;
exit_checks:
    if (exitFlag != 0) {
        int index;
        if (g_battle_scene_context->result_phase == 1 &&
            g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] == 2) return;
        story_event_reload_programs();
        i = func_0004813C(16);
        story_event_free_programs();
        if ((battle_get_clash_flag_08() != 0 || battle_get_session_flags() != 0) &&
            battle_roster_either_side_has_no_eligible_actors() == 0 && i == 0 && g_battle_scene_context->forced_result_mode == 0) {
            for (index = 0; index < 20; index++) {
                TerminalCommandRecord *other = battle_roster_lookup_actor(index);
                if (battle_actor_is_absent_or_has_flag_0(other) == 0) {
                    int third;
                    other->actions_used = 0;
                    third = battle_formation_row_to_rank(other->formation_row) & 255;
                    other->action_limit = class_get_row_attack_count(other->primary_class_id.bytes.low, other->secondary_class_id.bytes.low, third) & 255;
                }
            }
            D_801CE8C4 = 1;
            func_002158E4();
            if (g_battle_scene_context->result_phase == 1 &&
                g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] == 9) {
                D_801CE8C4 = 0;
                g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] = 2;
            }
        } else if (g_battle_scene_context->result_phase == 1 &&
                   g_battle_scene_context->field_606E[g_battle_scene_context->field_6072] < 2) {
            if (g_battle_scene_context->field_6088 != 0) {
                battle_dispatch_state_selector(11);
            } else {
                battle_dispatch_state_selector(9);
            }
        }
    }
}
