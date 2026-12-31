#include "battle-state.h"
#include "common/bcopy.h"
#include "game/battle_panel_record.h"
#include "game/class_field_lookups.h"
#include "game/character_record.h"
#include "game/battle_clash.h"
#include "game/combat_selector.h"
#include "game/combat_evaluator.h"
void lc_attack_caption_name(int, int);
/* Adapted from accepted battle_command_playback.c, SHA256 3e6a437379b6fd93bddf0673d61173032ecac2452c2f14aad201c973bad1c9a3.
 * The original source remains unchanged. */

/* Private whole-owner reconstruction. A matching command stays in the loop;
 * mismatch counters form the separate final branch.
 * ROM 21EBBC..2213DC includes the 988-byte continuation.
 * Unresolved command fields keep their offset names. */

typedef union TerminalCommandPose {
    Panel1F panel;
    struct {
        Func001F0E64Record record;
        u8 tail4C[4];
    } view;
    struct {
        Func001F197CState state;
        u8 tail48[8];
    } calculation;
    u32 words[20];
} TerminalCommandPose;

/* Address view for every possible u8 index at offset606E. The256-byte
 * window expresses the address range, not an established logical table size. */
typedef struct TerminalExitByteView {
    u8 prefix[0x606E];
    u8 window606E[256];
} TerminalExitByteView;

typedef struct TerminalCommandPayload {
    u8 bytes[8];
} TerminalCommandPayload;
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
    BattleRosterRecord *owner;
    TerminalCommandPose pose;
    int phase;
} TerminalCommandChild;

static inline TerminalCommandChild *extra_child(BattleRosterRecord *actor, int slot) {
    return ((TerminalCommandChild **)actor->unknown18)[slot];
}

static inline s32 *motion_state(BattleRosterRecord *actor) {
    return (s32 *)actor->unknown74;
}

typedef struct TerminalCommandVector {
    float x, y, z;
} TerminalCommandVector;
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

#include "game/battle_callbacks.h"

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
extern u8 battle_art_get_source_distance_adjustment(int, int),
    battle_art_get_target_distance_adjustment(int, int);
extern void func_00208DC8(void *, int), battle_dispatch_state_selector(int);
extern int battle_formation_column_to_world_z(int), battle_formation_row_to_world_x(int);
extern int battle_get_clash_flag_08(void), battle_get_session_flags(void), func_0020BFE4(void);
extern int battle_actor_is_side_one(void *), battle_actor_is_side_zero(void *);
extern void *battle_roster_lookup_actor(u32);
extern void func_0020C4B8(int, int, int, int *, int *);
extern u8 battle_formation_row_to_rank(int);
extern int battle_count_soldiers_from_hp(int, int), battle_actor_limit_hp_gain(void *, int);
extern int battle_roster_find_actor_index(void *),
    battle_roster_either_side_has_no_eligible_actors(void);
extern void func_0020FA04(void *, int), func_002158E4(void);
extern void func_0021AE6C(float, int), battle_actor_sync_from_player_record(void *),
    battle_actor_write_back_record(void *);
extern u32 battle_command_next_offset(u32);
extern void battle_actor_increase_stat_modifier(void *),
    battle_actor_decrease_stat_modifier(void *), func_0021D7CC(void *);
extern void func_0021D7F0(TerminalMotionState *, int, int);
extern void func_0021DCA4(TerminalMotionState *, BattleRosterRecord *);
extern void func_0021E070(TerminalMotionState *, TerminalMotionActor *);
extern void func_0021E2C4(TerminalMotionState *, float, float, u8);
extern void func_0021E50C(TerminalMotionState *);
extern void func_0021E99C(TerminalCopyState *, TerminalCopyState *);
extern void *battle_roster_init_class_change_replacement(void *, int, int);
extern void func_00224D18(void *, u8 *), battle_effect_spawn(void *, int, int);
extern void func_0022EF50(void *), func_0025FC94(int, u8 *, u8 *, u8 *);
extern void func_0025FD90(s16, s16 *, s16 *);

#define POSE(child) (&((TerminalCommandChild *)(child))->pose.view.record)
#define SELECTED_CHILDREN()                                                                        \
    for (i = 0; i < 3u; i++)                                                                       \
        if (((playback(record)->byteA5 >> i) & 1) != 0 && record->primary_children[i] != 0)
#define COPY_TRIPLE(child, selector)                                                               \
    (child)->half2E = D_801D0738[(selector) * 3];                                                  \
    (child)->half30 = D_801D0738[(selector) * 3 + 1];                                              \
    (child)->half32 = D_801D0738[(selector) * 3 + 2]
#define ACCOUNT_VALUE()                                                                            \
    if (battle_actor_is_side_zero(record) != 0)                                                    \
        func_0021AE6C(0.0f, value);                                                                \
    if (battle_actor_is_side_zero(record) != 0)                                                    \
        scene_tail()->side0_score += value;                                                        \
    else                                                                                           \
        scene_tail()->side1_score += value
#define CLEAR_PAIRS()                                                                              \
    SELECTED_CHILDREN() {                                                                          \
        func_001F0F90(record->primary_children[i]);                                                \
        battle_scene_remove_secondary_node(record->secondary_children[i]);                         \
        ((TerminalCommandChild *)record->primary_children[i])->word18 = 0;                         \
        ((TerminalCommandChild *)record->secondary_children[i])->word18 = 0;                       \
        record->primary_children[i] = 0;                                                           \
        record->secondary_children[i] = 0;                                                         \
    }

/* Give each command its own inline expansion before the compiler
 * merges equivalent extra-record updates in its late jump pass. */
static inline void update_extras(BattleRosterRecord *record) {
    TerminalCommandChild *child;
    int selector;
    child = extra_child(record, 0);
    if (child != 0) {
        selector = (s16)child->pose.view.record.field_04;
        if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
            func_001F0E64(POSE(child), (u32)selector + 2);
    }
    {
        TerminalCommandChild *second = extra_child(record, 1);
        if (second != 0) {
            selector = (s16)second->pose.view.record.field_04;
            if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
                func_001F0E64(POSE(second), (u32)selector + 2);
        }
    }
}

int lc_strike_command(u8 *);
u8 *lc_strike_targets(void);
u8 *lc_strike_flags(void);
int lc_strike_result(void *, u32);
void lc_strike_end(void);
int lc_strike_round_mode(void);
static u8 lc_phys_src[16][12];
static u8 lc_phys_dst[16][20];
static u8 lc_phys_flg[16][20];
static u8 lc_phys_ring;
void lc_attack_playback(void) {
    s16 interpolationOutput[4];
    s16 interpolationInput[9];
    TerminalCommandVector firstVector, secondVector;
    BattleRosterRecord firstCopy, secondCopy;
    struct {
        int x, y;
    } firstOutput;
    TerminalCommandPose copiedPose;
    int secondOutputX, secondOutputY;
    int exitFlag;
    BattleRosterRecord *record;
    u8 *command;
    int raw;
    u32 waitLimit;
    int i;

    exitFlag = 0;
    for (;;) {
        command = g_battle_command_stream->commands + stream_tail()->cursor;
        waitLimit = command[1];
        raw = command[0];
        if (command[2] == g_battle_command_stream->elapsed) {
            g_battle_command_stream->elapsed = 0;
            switch (raw) {
            case 0x41: /* 21EC4C */
                /* Retain High Attack's final phase handoff. */
                finish_stream(stream_tail()->cursor, stream_tail()->length);
                D_801CE8C4 = 0;
                exitFlag = 1;
                goto exit_checks;
            case 0x40: /* 21EC60 -> 21F268 */
                goto wait_command;
            case 0x16: { /* 21EC6C */
                u8 *firstEnd, *secondEnd, *scan;
                int slot;
                int repeated = lc_strike_command(command);
                BattleRosterRecord *source;
                int firstSide, mode, flag;
                u32 childIndex;
                firstEnd = command + 5;
                while (*firstEnd != 255)
                    firstEnd++;
                secondEnd = firstEnd + 1;
                while (*secondEnd != 255)
                    secondEnd++;
                stream_tail()->field_821 = command[5];
                stream_tail()->field_822 = 1;
                stream_tail()->mode = command[4] < 136 ? command[4] : 135;
                source = battle_roster_lookup_actor(stream_tail()->field_821);
                bcopy(command + 5, playback(source)->sources, 12);
                bcopy(firstEnd + 1, playback(source)->targets, 12);
                bcopy(secondEnd + 1, playback(source)->flags, 12);
                playback(source)->sources[11] = 255;
                playback(source)->targets[11] = 255;
                playback(source)->flags[11] = 255;
                if ((u32)(stream_tail()->mode - 0x2F) < 4u) {
                    int count = 1;
                    u32 sourceIndex;
                    for (sourceIndex = 0; sourceIndex < 20u; sourceIndex++) {
                        BattleRosterRecord *other;
                        other = battle_roster_lookup_actor(sourceIndex);
                        if (battle_actor_is_absent_or_has_flag_0(other) != 0 || other == source)
                            continue;
                        firstSide = battle_actor_is_side_zero(other);
                        if (firstSide == battle_actor_is_side_zero(source)) {
                            playback(source)->sources[count] =
                                battle_roster_find_actor_index(other);
                            count++;
                        }
                    }
                    /* This unsigned identity equals count. It retains a real
                 * firstEnd reference until the compiler folds the expression. */
                    playback(source)->sources[((u32)count | (u32)firstEnd) & (u32)count] = 255;
                }
                if (playback(source)->targets[0] == 255) {
                    playback(source)->targets[0] = battle_actor_is_side_zero(source) ? 0x18 : 0x2A;
                    playback(source)->targets[1] = 255;
                }
                func_0025FC94(command[4], playback(source)->sources,
                              repeated ? lc_strike_targets() : playback(source)->targets,
                              repeated ? lc_strike_flags() : playback(source)->flags);
                stream_tail()->remaining = 0;
                firstEnd++;
                for (;;) {
                    if (*firstEnd != 255) {
                        if (*firstEnd < 20)
                            stream_tail()->remaining++;
                        firstEnd++;
                    } else {
                        break;
                    }
                }
                switch (stream_tail()->mode) {
                case 0x61:
                case 0x66:
                case 0x6B:
                    stream_tail()->remaining++;
                    break;
                default:
                    break;
                }
                stream_tail()->group++;
                for (i = 0; i < 20u; i++) {
                    BattleRosterRecord *other;
                    other = battle_roster_lookup_actor(i);
                    if (battle_actor_is_absent_or_has_flag_0(other) == 0) {
                        playback(other)->queued = 0;
                        playback(other)->reload = 0;
                    }
                }
                if (func_0020BFE4() != 0) {
                    for (i = 0, flag = 0; i < 20u; i++, flag = 0) {
                        BattleRosterRecord *other;
                        TerminalCommandChild *child;
                        other = battle_roster_lookup_actor(i);
                        if (battle_actor_is_side_zero(other) != 0) {
                            int skipMode;
                            mode = stream_tail()->mode;
                            skipMode = ((mode == 7) | (mode == 15)) ||
                                       ((mode == 23) | (mode == 31)) ||
                                       ((mode == 38) | (mode == 46));
                            if (skipMode != 0)
                                continue;
                        }
                        if (battle_actor_is_absent_or_has_flag_0(other) != 0)
                            continue;
                        if (source->primary_class_id.word == 0x87 &&
                            battle_actor_has_flag_12(other) != 0)
                            flag = 1;
                        for (slot = 0; playback(source)->sources[slot] != 255; slot++)
                            if (playback(source)->sources[slot] == i) {
                                flag = 1;
                                break;
                            }
                        for (slot = 0; playback(source)->targets[slot] != 255; slot++)
                            if (playback(source)->targets[slot] == i) {
                                flag = 2;
                                break;
                            }
                        for (childIndex = 0; childIndex < 3u; childIndex++) {
                            TerminalCommandPayload *payload;
                            child = other->primary_children[childIndex];
                            if (child == 0)
                                continue;
                            payload = &child->payload;
                            interpolationInput[0] = child->payload.bytes[1];
                            interpolationInput[1] = child->payload.bytes[2];
                            interpolationInput[2] = child->payload.bytes[3];
                            interpolationInput[3] = child->payload.bytes[4];
                            interpolationInput[5] = child->payload.bytes[5];
                            interpolationInput[6] = child->payload.bytes[6];
                            interpolationInput[7] = child->payload.bytes[7];
                            /* Input [4]/[8] are not initialized by this caller. */
                            func_0025FD90(payload->bytes[0], interpolationInput,
                                          interpolationOutput);
                            child->payload.bytes[5] = (u16)interpolationOutput[0];
                            child->payload.bytes[6] = (u16)interpolationOutput[1];
                            child->payload.bytes[7] = (u16)interpolationOutput[2];
                            if (flag != 0) {
                                child->payload.bytes[4] = 255;
                                child->payload.bytes[3] = 255;
                                child->payload.bytes[2] = 255;
                            } else {
                                int payloadOffset;
                                payloadOffset = stream_tail()->mode * 3;
                                child->payload.bytes[2] = D_8021FEE0[payloadOffset];
                                payloadOffset = stream_tail()->mode * 3;
                                child->payload.bytes[3] = D_8021FEE0[payloadOffset + 1];
                                payloadOffset = stream_tail()->mode * 3;
                                child->payload.bytes[4] = D_8021FEE0[payloadOffset + 2];
                            }
                            payload->bytes[0] = 0;
                            payload->bytes[1] = 10;
                        }
                        if (extra_child(other, 0) != 0)
                            extra_child(other, 0)->payload =
                                ((TerminalCommandChild *)other->primary_children[0])->payload;
                        if (extra_child(other, 1) != 0)
                            extra_child(other, 1)->payload =
                                ((TerminalCommandChild *)other->primary_children[0])->payload;
                    }
                }
                goto advance_command;
            }
            case 0x42: {
                u8 *firstEnd = command + 5;
                u8 *secondEnd;
                BattleRosterRecord *source;
                u32 ring = lc_phys_ring++ & 15u;
                u8 *srcBuf = lc_phys_src[ring];
                u8 *dstBuf = lc_phys_dst[ring];
                u8 *flgBuf = lc_phys_flg[ring];
                int n = 0;
                while (*firstEnd != 255) {
                    if (n < 11) srcBuf[n++] = *firstEnd;
                    firstEnd++;
                }
                srcBuf[n] = 255;
                secondEnd = firstEnd + 1;
                n = 0;
                while (*secondEnd != 255) {
                    if (n < 19) dstBuf[n++] = *secondEnd;
                    secondEnd++;
                }
                dstBuf[n] = 255;
                {
                    u8 *flgSrc = secondEnd + 1;
                    n = 0;
                    while (*flgSrc != 255) {
                        if (n < 19) flgBuf[n++] = *flgSrc;
                        flgSrc++;
                    }
                    flgBuf[n] = 255;
                }
                source = battle_roster_lookup_actor(command[5]);
                if (dstBuf[0] == 255 && source != 0) {
                    dstBuf[0] = battle_actor_is_side_zero(source) ? 0x18 : 0x2A;
                    dstBuf[1] = 255;
                }
                func_0025FC94(command[4], srcBuf, dstBuf, flgBuf);
                goto advance_command;
            }
            case 0x17: { /* 21F174 */
                BattleRosterRecord *source = battle_roster_lookup_actor(command[5]);
                if (source == 0)
                    goto advance_command;
                bcopy(command + 5, playback(source)->sources, 12);
                bcopy(command + 7, playback(source)->targets, 12);
                func_0025FC94(command[3], playback(source)->sources, playback(source)->targets, 0);
                goto advance_command;
            }
            case 0x20: /* 21F1C4 */
                if (stream_tail()->field_822 != 0) {
                    /* Keep a reached barrier reached while its visual is active.
                 * Resetting this timer to zero lets later impact seeks escape
                 * past a positive-delay barrier into the following attack. */
                    g_battle_command_stream->elapsed = command[2];
                    goto exit_checks;
                }
                lc_strike_end();
                goto advance_command;
            case 0x1E:
            case 0x38:
                goto advance_command;
            default:
                break;
            }

            record = battle_roster_lookup_actor(command[3]);
            if (record == 0)
                goto advance_command;
            waitLimit = command[1];
            if (record != 0) {
                if (raw != 0x33) {
                    playback(record)->byteA5 = command[4];
                    playback(record)->byteA6 = command[5];
                    playback(record)->byteA7 = command[6];
                    playback(record)->byteA8 = command[7];
                    playback(record)->byteA9 = command[8];
                    playback(record)->byteAA = command[9];
                }
            }
            switch (raw) {
            case 0x1C: /* 21F254 */
                record->actions_used = (u32)record->actions_used + 1u;
            wait_command:
                if (stream_tail()->wait_limit < waitLimit)
                    stream_tail()->wait_limit = waitLimit;
                break;
            case 1: { /* 21F280: all three slots; skip absent children */
                u32 index;
                for (index = 0; index < 3u; index++)
                    if (record->primary_children[index] != 0)
                        battle_pose_reset_state(
                            &((TerminalCommandChild *)record->primary_children[index])->pose.panel,
                            0);
                break;
            }
            case 2: { /* 21F2B4 */
                TerminalCommandChild *child;
                BattleRosterRecord *target;
                u8 sourceAdjustment, targetAdjustment;
                int adjustment, currentX;
                float distance, shortened, xIncrement, zIncrement;
                SELECTED_CHILDREN() {
                    *attack_target(record) = playback(record)->byteA6;
                    target = battle_roster_lookup_actor(playback(record)->byteA6);
                    child = record->primary_children[i];
                    sourceAdjustment = battle_art_get_source_distance_adjustment(
                        child->owner->primary_class_id.word, child->owner->secondary_class_id.word);
                    targetAdjustment = battle_art_get_target_distance_adjustment(
                        target->primary_class_id.word, target->secondary_class_id.word);
                    firstVector.x = child->currentX;
                    firstVector.y = 0.0f;
                    firstVector.z = child->currentZ;
                    adjustment = (int)sourceAdjustment + (int)targetAdjustment;
                    secondVector.x = battle_formation_row_to_world_x(target->formation_row);
                    secondVector.y = 0.0f;
                    secondVector.z = battle_formation_column_to_world_z(target->formation_column);
                    distance = vec3_distance(&firstVector, &secondVector);
                    currentX = child->currentX;
                    shortened = distance - (float)adjustment;
                    xIncrement =
                        shortened * (float)(int)((u32)target->world_x - currentX) / distance;
                    zIncrement =
                        shortened * (float)(int)((u32)target->world_z - child->currentZ) / distance;
                    func_0021D7F0((TerminalMotionState *)child, (int)((float)currentX + xIncrement),
                                  (int)((float)child->currentZ + zIncrement));
                    func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA7);
                }
                *motion_state(record) = 2;
                break;
            }
            case 3: /* 21F440 */
                SELECTED_CHILDREN() {
                    BattleRosterRecord *target;
                    *attack_target(record) = playback(record)->byteA6;
                    target = battle_roster_lookup_actor(playback(record)->byteA6);
                    func_0021E070((TerminalMotionState *)record->primary_children[i],
                                  (TerminalMotionActor *)target);
                    func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA7);
                }
                *motion_state(record) = 2;
                break;
            case 4: { /* 21F4AC */
                TerminalCommandChild *child;
                BattleRosterRecord *target;
                int deltaX, deltaZ, x, z, travel;
                SELECTED_CHILDREN() {
                    *attack_target(record) = playback(record)->byteA6;
                    target = battle_roster_lookup_actor(playback(record)->byteA6);
                    child = record->primary_children[i];
                    deltaX = (u32)target->world_x - child->owner->world_x;
                    if (deltaX <= 0)
                        deltaX = (u32)child->owner->world_x - target->world_x;
                    deltaZ = (u32)target->world_z - child->owner->world_z;
                    if (deltaZ <= 0)
                        deltaZ = (u32)child->owner->world_z - target->world_z;
                    x = battle_formation_row_to_world_x(
                        battle_actor_is_side_zero(child->owner) ? 5 : 3);
                    if ((int)((u32)x - child->owner->world_x) > 0) {
                        travel = (u32)x - child->owner->world_x;
                    } else {
                        travel = (u32)child->owner->world_x - x;
                    }
                    /* This single-pass C loop retains KMC's loop notes around
                 * the quotient. They keep the following loads after the divide
                 * and preserve the retail allocation without extra operations. */
                    do {
                        z = (int)((u32)deltaZ * travel) / deltaX;
                    } while (0);
                    {
                        int ownerZ = child->owner->world_z;
                        z = target->formation_column < child->owner->formation_column
                                ? (u32)ownerZ - z
                                : (u32)z + ownerZ;
                    }
                    func_0021D7F0((TerminalMotionState *)child, x, z);
                    func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA7);
                }
                *motion_state(record) = 2;
                break;
            }
            case 5: /* 21F5E0 */
                SELECTED_CHILDREN()
                func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA6);
                *motion_state(record) = 5;
                break;
            case 6: /* 21F630 */
                SELECTED_CHILDREN()
                func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA6);
                *motion_state(record) = 6;
                if (func_0020BFE4() == 0) {
                    bcopy(record, &firstCopy, sizeof(BattleRosterRecord));
                    func_0022EF50(&firstCopy);
                    battle_effect_spawn(record, 14, (int)firstCopy.action_id);
                }
                break;
            case 7: /* 21F6AC */
                SELECTED_CHILDREN()
                func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA6);
                *motion_state(record) = 6;
                if (func_0020BFE4() == 0) {
                    bcopy(record, &secondCopy, sizeof(BattleRosterRecord));
                    func_0022EF50(&secondCopy);
                    battle_effect_spawn(record, 14, (int)secondCopy.action_id);
                }
                break;
            case 0x21: { /* 21F734 */
                BattleRosterRecord *target = battle_roster_lookup_actor(playback(record)->byteA7);
                func_0021DCA4((TerminalMotionState *)record->primary_children[0],
                              (BattleRosterRecord *)target);
                func_001F0E64(POSE(record->primary_children[0]), playback(record)->byteA6);
                *motion_state(record) = 0x21;
                break;
            }
            case 8: /* 21F764 */
                SELECTED_CHILDREN() {
                    func_0021E50C((TerminalMotionState *)record->primary_children[i]);
                    func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA6);
                }
                *attack_target(record) = -1;
                *motion_state(record) = 8;
                break;
            case 9: /* 21F7C4 */
                SELECTED_CHILDREN() {
                    func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA6);
                    func_0021E99C((TerminalCopyState *)record->primary_children[i],
                                  (TerminalCopyState *)record->secondary_children[i]);
                }
                *motion_state(record) = 1;
                break;
            case 10: /* 21F81C */
                SELECTED_CHILDREN() {
                    func_0021E50C((TerminalMotionState *)record->primary_children[i]);
                    func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA6);
                    ((TerminalCommandChild *)record->primary_children[i])->phase =
                        playback(record)->byteA7;
                }
                *attack_target(record) = -1;
                *motion_state(record) = 10;
                break;
            case 11: { /* 21F888 */
                char *effect;
                int side;
                if (playback(record)->byteA8 != 0)
                    SELECTED_CHILDREN()
                    func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA8);
                if (func_0020BFE4() == 0)
                    battle_effect_spawn(
                        record, 14, battle_effect_id_to_attack_id(playback(record)->byteA7) & 255);
                effect =
                    attack_get_name(battle_effect_id_to_attack_id(playback(record)->byteA7) & 255);
                side = battle_actor_is_side_zero(record);
                lc_attack_caption_name(
                    battle_effect_id_to_attack_id(playback(record)->byteA7) & 255, side);
                break;
            }
            case 12: { /* 21F934 */
                int value = (playback(record)->byteA6 << 8) + playback(record)->byteA7;
                playback(record)->timer = 10;
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    if (battle_actor_has_flag_1(record) == 0) {
                        func_001F0E64(POSE(child), 17);
                    } else {
                        child->phase = 0;
                    }
                    COPY_TRIPLE(child, playback(record)->byteA8);
                }
                if (value != 65535) {
                    battle_effect_spawn(record, 1, value);
                    if (value >= record->hp) {
                        value = record->hp;
                        record->hp = 0;
                    } else
                        record->hp -= value;
                    ACCOUNT_VALUE();
                }
                if (battle_actor_has_flag_1(record) != 0)
                    func_00208DC8(D_800EB290,
                                  playback(record)->screen_x < 160 ? D_801CEF14 : D_801CEF16);
                *motion_state(record) = 12;
                break;
            }
            case 0x32: { /* 21FAD8: distinct body and coordinate outputs */
                int value = (playback(record)->byteA6 << 8) + playback(record)->byteA7;
                playback(record)->timer = 10;
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    if (battle_actor_has_flag_1(record) == 0) {
                        func_001F0E64(POSE(child), 17);
                    } else {
                        child->phase = 0;
                    }
                    COPY_TRIPLE(child, playback(record)->byteA8);
                }
                firstOutput.x = battle_actor_is_side_zero(record) ? (u32)record->world_x + 38
                                                                  : (u32)record->world_x - 38;
                func_0020C4B8(firstOutput.x, (*(s32 *)record->world_y_bytes), record->world_z,
                              &firstOutput.x, &firstOutput.y);
                {
                    int x = firstOutput.x, y = firstOutput.y;
                    playback(record)->screen_x = x;
                    playback(record)->screen_y = y;
                }
                if (value != 65535) {
                    battle_effect_spawn(record, 1, value);
                    if (value >= record->hp) {
                        value = record->hp;
                        record->hp = 0;
                    } else
                        record->hp -= value;
                    ACCOUNT_VALUE();
                }
                if (battle_actor_has_flag_1(record) != 0)
                    func_00208DC8(D_800EB290,
                                  playback(record)->screen_x < 160 ? D_801CEF14 : D_801CEF16);
                *motion_state(record) = 0x32;
                break;
            }
            case 0x2D: /* 21FCD0 */
                SELECTED_CHILDREN()((TerminalCommandChild *)record->primary_children[i])->phase = 0;
                *motion_state(record) = 0x2D;
                func_00208DC8(D_800EB290,
                              playback(record)->screen_x < 160 ? D_801CEF14 : D_801CEF16);
                break;
            case 13: /* 21FD44 */
                SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 18);
                *motion_state(record) = 1;
                break;
            case 14: /* 21FD90 */
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    u32 absent =
                        (battle_art_get_class_response_byte(record->primary_class_id.word,
                                                            record->secondary_class_id.word) &
                         255) == 0;
                    func_001F0E64(POSE(child), ((0u - absent) & 23) | 21);
                }
                battle_effect_spawn(record, 3, 0);
                break;
            case 15: /* 21FDF8 */
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    func_001F0E64(POSE(child), (battle_art_get_class_response_byte(
                                                    record->primary_class_id.word,
                                                    record->secondary_class_id.word) &
                                                255)
                                                   ? 22
                                                   : 24);
                }
                *motion_state(record) = 1;
                break;
            case 16: { /* 21FE5C */
                int value = (playback(record)->byteA6 << 8) + playback(record)->byteA7;
                playback(record)->timer = 10;
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    func_001F0E64(POSE(child), 25);
                    COPY_TRIPLE(child, playback(record)->byteA8);
                }
                battle_effect_spawn(record, 7, value);
                if (value >= record->hp) {
                    value = record->hp;
                    record->hp = 0;
                } else
                    record->hp -= value;
                ACCOUNT_VALUE();
                break;
            }
            case 17: /* 21FF9C */
                playback(record)->timer = 10;
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    func_001F0E64(POSE(child), 25);
                    COPY_TRIPLE(child, playback(record)->byteA6);
                }
                battle_effect_spawn(record, 13, 0);
                break;
            case 18: /* 220044 */
                SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 26);
                *motion_state(record) = 1;
                break;
            case 19:
            case 0x30: { /* 220090 */
                int divisor;
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    func_001F0E64(POSE(child), 29);
                    copiedPose = child->pose; /* complete 80-byte 44..94 extent */
                    divisor = func_001F197C(record, &copiedPose.calculation.state, 0);
                    if (divisor == 0)
                        divisor = 1;
                    child->phase = 255 / divisor;
                }
                *motion_state(record) = 19;
                if (battle_actor_secondary_class_is_one(record) == 0 ||
                    battle_count_soldiers_from_hp(record->hp, record->max_hp) == 0) {
                    TerminalCommandChild *child;
                    int selector;
                    child = extra_child(record, 0);
                    if (child != 0) {
                        selector = (s16)child->pose.view.record.field_04;
                        if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
                            func_001F0E64(POSE(child), (u32)selector + 2);
                    }
                    child = extra_child(record, 1);
                    if (child != 0) {
                        selector = (s16)child->pose.view.record.field_04;
                        if (selector != 0 && ((u32)(selector - 1) & 3u) < 2u)
                            func_001F0E64(POSE(child), (u32)selector + 2);
                    }
                }
                if (raw == 0x30)
                    battle_effect_spawn(record, 18, 0);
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
                if (raw != 0x31 || battle_get_clash_flag_08() != 0 ||
                    battle_get_session_flags() != 0)
                    break;
                if (battle_actor_is_side_zero(record) != 0) {
                    u16 *counter = &D_80196A70;
                    int counterValue = *counter + 1;
                    if (counterValue >= 10000)
                        counterValue = 9999;
                    *counter = counterValue;
                } else {
                    BattleSceneContext *state = scene_tail();
                    int counterIndex = state->field_608D;
                    state->field_608D = counterIndex + 1;
                    state->field_608E[counterIndex] = record->level;
                }
                switch (record->primary_class_id.word) {
                case 0x58:
                    event = 0xA4;
                    break;
                case 0x5A:
                    event = 0xA5;
                    break;
                case 0x59:
                    event = 0xA6;
                    break;
                case 0x5B:
                    event = 0xA7;
                    break;
                case 0x5C:
                    event = 0xA8;
                    break;
                default:
                    goto after_record_dispatch;
                }
                event_flag_set(event, 1);
            after_record_dispatch:
                character_delete_record(battle_actor_is_side_one(record) & 255,
                                        record->member_index);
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
                *motion_state(record) = 1;
                break;
            case 0x18: { /* 220434 */
                int value = (playback(record)->byteA6 << 8) + playback(record)->byteA7;
                SELECTED_CHILDREN()((TerminalCommandChild *)record->primary_children[i])->word00 =
                    (void *)func_001F7370;
                record->hp += battle_actor_limit_hp_gain(record, value);
                battle_effect_spawn(record, 2, value);
                break;
            }
            case 0x19: /* 2204B4 */
                SELECTED_CHILDREN()((TerminalCommandChild *)record->primary_children[i])->word00 =
                    (void *)func_001F7148;
                break;
            case 0x1A: /* 2204FC */
                playback(record)->timer = 10;
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    if (battle_actor_has_flag_1(record) == 0)
                        func_001F0E64(POSE(child), 32);
                    COPY_TRIPLE(child, playback(record)->byteA7);
                }
                record->battle_flags |= 8;
                *motion_state(record) = 0x1A;
                battle_effect_spawn(record, 6, 0);
                if (battle_actor_has_flag_1(record) == 0)
                    func_0020FA04(record, 9);
                break;
            case 0x1B: { /* 2205E8 */
                u32 clearedFlags;
                SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 33);
                clearedFlags = record->battle_flags & ~8u;
                *motion_state(record) = 1;
                record->battle_flags = clearedFlags;
                battle_effect_spawn(record, 11, 0);
                update_extras(record);
                break;
            }
            case 0x23: /* 22065C */
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    child->word00 = (void *)func_001F7584;
                    child->phase = 0;
                    func_001F0E64(POSE(child), 38);
                }
                record->battle_flags |= 2;
                *motion_state(record) = 0x23;
                battle_effect_spawn(record, 4, 0);
                update_extras(record);
                break;
            case 0x24: /* 2206DC */
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    child->word00 = (void *)func_001F7828;
                    child->phase = 0;
                    func_001F0E64(POSE(child), 39);
                    child->pose.view.record.field_08 = 3;
                }
                record->battle_flags &= ~2u;
                *motion_state(record) = 0x24;
                battle_effect_spawn(record, 11, 0);
                break;
            case 0x25: /* 220768 */
                SELECTED_CHILDREN() {
                    if (battle_actor_has_flag_1(record) == 0 &&
                        battle_actor_has_flag_3(record) == 0)
                        func_001F0E64(POSE(record->primary_children[i]), 34);
                }
                record->battle_flags |= 4;
                *motion_state(record) = 0x25;
                battle_effect_spawn(record, 5, 0);
                if (battle_actor_has_flag_1(record) == 0 && battle_actor_has_flag_3(record) == 0)
                    func_0020FA04(record, 5);
                break;
            case 0x26: { /* 220824 */
                u32 clearedFlags;
                SELECTED_CHILDREN() func_001F0E64(POSE(record->primary_children[i]), 35);
                clearedFlags = record->battle_flags & ~4u;
                *motion_state(record) = 1;
                record->battle_flags = clearedFlags;
                battle_effect_spawn(record, 11, 0);
                update_extras(record);
                break;
            }
            case 0x27: /* 220898 */
                record->battle_flags |= 16;
                func_0021D7CC(record);
                battle_effect_spawn(record, 8, 0);
                if (battle_actor_has_flag_1(record) == 0 && battle_actor_has_flag_3(record) == 0 &&
                    battle_actor_has_flag_2(record) == 0)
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
                record->alignment += playback(record)->byteA5;
                break;
            case 0x35: /* 2209F4 */
                record->experience += playback(record)->byteA5;
                break;
            case 0x36: /* 220A08 */
                battle_effect_spawn(record, playback(record)->byteA5,
                                    (playback(record)->byteA6 << 8) | playback(record)->byteA7);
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
                    func_001F0E64(POSE(child), 5);
                    child->phase = 10;
                }
                *motion_state(record) = 0x2E;
                break;
            case 0x2F: /* 220AD0 */
                SELECTED_CHILDREN() {
                    TerminalCommandChild *child = record->primary_children[i];
                    func_001F0E64(POSE(child), 11);
                    child->phase = 10;
                }
                *motion_state(record) = 0x2F;
                break;
            case 0x33: /* 220B28 */
                func_0020C4B8(record->world_x, (*(s32 *)record->world_y_bytes), record->world_z,
                              &secondOutputX, &secondOutputY);
                secondOutputX = (u32)secondOutputX - 160;
                secondOutputY = (u32)secondOutputY - 120;
                func_001FF868((s16)(0u - secondOutputX), (s16)(0u - secondOutputY), 128, 128, 2);
                stream_tail()->field_82D = 24;
                break;
            case 0x34: { /* 220B9C */
                int finalComponent;
                D_801CEAAC = D_801D0738[playback(record)->byteA6 * 3];
                D_801CEAAD = D_801D0738[playback(record)->byteA6 * 3 + 1];
                finalComponent = D_801D0738[playback(record)->byteA6 * 3 + 2];
                D_801CEAA9 = 128;
                D_801CEAAE = finalComponent;
                stream_tail()->field_82C = 4;
                break;
            }
            case 0x1F: { /* 220C18 */
                if (lc_strike_result(record, stream_tail()->cursor))
                    break;
                for (i = 7; i >= 0; i--)
                    playback(record)->results[i + 1] = playback(record)->results[i];
                playback(record)->results[1] = stream_tail()->cursor;
                if (playback(record)->queued != 0)
                    playback(record)->reload = 1;
                playback(record)->queued++;
                break;
            }
            case 0x1D: /* 220C64 */
                SELECTED_CHILDREN()
                func_001F0E64(POSE(record->primary_children[i]), playback(record)->byteA6);
                break;
            case 0x39: { /* 220CB0 */
                BattleRosterRecord *replacement_actor;
                int mode;
                record->battle_flags |= 0x800;
                replacement_actor = battle_roster_init_class_change_replacement(
                    record, playback(record)->byteA5, playback(record)->byteA6);
                ((TerminalCommandChild *)record->primary_children[0])->phase = 8;
                {
                    TerminalCommandChild *second = replacement_actor->secondary_children[0];
                    TerminalCommandChild *first = replacement_actor->primary_children[0];
                    second->value34 = 0;
                    first->value34 = 0;
                }
                ((TerminalCommandChild *)replacement_actor->primary_children[0])->phase =
                    ((TerminalCommandChild *)record->primary_children[0])->phase;
                mode = 0;
                if (battle_actor_has_flag_3(record) != 0)
                    mode = 9;
                else if (battle_actor_has_flag_3(record) == 0 &&
                         battle_actor_has_flag_2(record) != 0)
                    mode = 5;
                else if (battle_actor_has_flag_3(record) == 0 &&
                         battle_actor_has_flag_2(record) == 0 &&
                         battle_actor_has_flag_4(record) != 0)
                    mode = 1;
                mode &= 255;
                if (mode != 0) {
                    func_001F0E64(POSE(replacement_actor->primary_children[0]),
                                  (s16)((TerminalCommandChild *)record->primary_children[0])
                                      ->pose.view.record.field_04);
                    func_0020FA04(replacement_actor, mode);
                }
                *motion_state(record) = 0x39;
                *motion_state(replacement_actor) = 1;
                battle_show_class_change_message((BattleRosterRecord *)record,
                                                 (BattleRosterRecord *)replacement_actor);
                break;
            }
            case 0x3A: { /* 220DC0 */
                int destinationIndex, sourceIndex;
                CharacterRecord *member;
                destinationIndex = battle_roster_find_actor_index(record);
                sourceIndex = playback(record)->byteA5;
                func_001F0F90(record->primary_children[0]);
                battle_scene_remove_secondary_node(record->secondary_children[0]);
                ((TerminalCommandChild *)record->primary_children[0])->word18 = 0;
                ((TerminalCommandChild *)record->secondary_children[0])->word18 = 0;
                record->primary_children[0] = 0;
                record->secondary_children[0] = 0;
                if (extra_child(record, 0) != 0)
                    extra_child(record, 0)->word18 = 0;
                if (extra_child(record, 1) != 0)
                    extra_child(record, 1)->word18 = 0;
                bcopy(&g_battle_scene_context->roster[sourceIndex],
                       &g_battle_scene_context->roster[destinationIndex],
                       sizeof(BattleRosterRecord));
                bzero(&g_battle_scene_context->roster[sourceIndex],
                              sizeof(BattleRosterRecord));
                {
                    TerminalCommandChild *second = record->secondary_children[0];
                    TerminalCommandChild *first = record->primary_children[0];
                    second->owner = record;
                    first->owner = record;
                }
                if (extra_child(record, 0) != 0)
                    extra_child(record, 0)->owner = record;
                if (extra_child(record, 1) != 0)
                    extra_child(record, 1)->owner = record;
                if (battle_actor_is_side_zero(record) != 0) {
                    if (g_battle_side0_source.squad_index < 30)
                        member = &g_player_character_records[record->member_index].record;
                    else
                        member = &g_scenario_character_records[record->member_index];
                } else {
                    if (g_battle_side1_source.squad_index < 30)
                        member = &g_player_character_records[record->member_index].record;
                    else
                        member = &g_scenario_character_records[record->member_index];
                }
                {
                    int secondary_class_id;
                    member->primary_class_id = record->primary_class_id.word;
                    secondary_class_id = record->secondary_class_id.word;
                    member->equipment_slot_3 = 0;
                    member->equipment_slot_2 = 0;
                    member->equipment_slot_1 = 0;
                    member->equipment_slot_0 = 0;
                    member->secondary_class_id = secondary_class_id;
                }
                record->equipment_slot_0 = class_get_default_equipment_slot_0(
                    record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
                record->equipment_slot_1 = class_get_default_equipment_slot_1(
                    record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
                record->equipment_slot_2 = class_get_default_equipment_slot_2(
                    record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
                record->equipment_slot_3 = class_get_default_equipment_slot_3(
                    record->primary_class_id.bytes.low, record->secondary_class_id.bytes.low);
                if (record->battle_flags & 0x800)
                    record->battle_flags &= ~0x800u;
                if (record->battle_flags & 0x2000)
                    record->battle_flags &= ~0x2000u;
                break;
            }
            case 0x3B: /* 220FB0: crosses original physical-part boundary */
                if (record == 0) {
                    if (stream_tail()->wait_limit < waitLimit)
                        stream_tail()->wait_limit = waitLimit;
                    record = (BattleRosterRecord *)(&g_battle_scene_context->roster[command[3]]);
                    func_00224D18(record, command + 3);
                    stream_tail()->resolution_byte |= playback(record)->byteA7 ? 2 : 1;
                    for (i = 0; i < 3u; i++) {
                        /* Original tests bit 1 for every slot, not bit i. */
                        if (((playback(record)->byteA5 >> 1) & 1) != 0 &&
                            record->primary_children[i] != 0) {
                            TerminalCommandChild *second, *first;
                            ((TerminalCommandChild *)record->primary_children[i])->phase = 17;
                            second = record->secondary_children[i];
                            first = record->primary_children[i];
                            second->value34 = 0;
                            first->value34 = 0;
                        }
                    }
                    *motion_state(record) = 0x3B;
                    playback(record)->byteA6 = 0;
                }
                func_001F3078(battle_actor_is_side_zero(record));
                break;
            case 0x3C: { /* 22108C */
                float x, z;
                x = battle_formation_row_to_world_x((battle_actor_is_side_zero(record) == 0) << 3);
                z = record->world_z;
                SELECTED_CHILDREN()
                func_0021E2C4((TerminalMotionState *)record->primary_children[i], x, z, 15);
                playback(record)->byteA6 = 0;
                *motion_state(record) = 0x3C;
                break;
            }
            case 0x3D: { /* 221110 */
                BattleRosterRecord *other;
                CLEAR_PAIRS();
                for (i = 0; i < 20; i++) {
                    other = battle_roster_lookup_actor(i);
                    if (other != 0 && (other->battle_flags & 0x800))
                        other->battle_flags &= ~0x800u;
                }
                bzero(&g_battle_scene_context->roster[command[3]],
                              sizeof(BattleRosterRecord));
                break;
            }
            case 0x3E: /* 2211D8 */
                playback(record)->byteA4 = playback(record)->byteA5;
                break;
            default:
                break;
            }
            goto advance_command;
        advance_command: {
            u32 next = battle_command_next_offset(stream_tail()->cursor);
            stream_tail()->cursor = next;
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
        if (scene_tail()->result_phase == 1 &&
            ((TerminalExitByteView *)scene_tail())->window606E[scene_tail()->field_6072] == 2)
            return;
        story_event_reload_programs();
        i = func_0004813C(16);
        story_event_free_programs();
        if ((battle_get_clash_flag_08() != 0 || lc_strike_round_mode() != 0) &&
            battle_roster_either_side_has_no_eligible_actors() == 0 && i == 0 &&
            scene_tail()->forced_result_mode == 0) {
            for (index = 0; index < 20; index++) {
                BattleRosterRecord *other = battle_roster_lookup_actor(index);
                if (battle_actor_is_absent_or_has_flag_0(other) == 0) {
                    int third;
                    other->actions_used = 0;
                    third = battle_formation_row_to_rank(other->formation_row) & 255;
                    other->action_limit =
                        class_get_row_attack_count(other->primary_class_id.bytes.low,
                                                   other->secondary_class_id.bytes.low, third) &
                        255;
                }
            }
            D_801CE8C4 = 1;
            func_002158E4();
            if (scene_tail()->result_phase == 1 &&
                ((TerminalExitByteView *)scene_tail())->window606E[scene_tail()->field_6072] == 9) {
                D_801CE8C4 = 0;
                ((TerminalExitByteView *)scene_tail())->window606E[scene_tail()->field_6072] = 2;
            }
        } else if (scene_tail()->result_phase == 1 &&
                   ((TerminalExitByteView *)scene_tail())->window606E[scene_tail()->field_6072] <
                       2) {
            if (scene_tail()->field_6088 != 0) {
                battle_dispatch_state_selector(11);
            } else {
                battle_dispatch_state_selector(9);
            }
        }
    }
}
