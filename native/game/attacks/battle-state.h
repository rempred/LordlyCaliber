#ifndef LC_BATTLE_STATE_H
#define LC_BATTLE_STATE_H

#include "high-attack.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/equipment_data.h"

/* Use High Attack's head and tail selection for both layouts. Only the
 * scheduling word within field_825 has a meaning specific to these owners. */
typedef struct {
    u8 reserved[4];
    s32 minimum_time;
} AttackSchedule;

static inline AttackSchedule *attack_schedule(void) {
    return (AttackSchedule *)&stream_tail()->remaining;
}

/* BattleRosterRecord leaves the target and timing words opaque. */
typedef struct {
    s32 effect_id;
    s32 duration[3];
    s32 recovery;
} AttackTiming;

static inline AttackTiming *attack_timing(BattleRosterRecord *actor) {
    return (AttackTiming *)actor->unknown80;
}

static inline s32 *attack_target(BattleRosterRecord *actor) {
    return (s32 *)actor->target_actor_index_bytes;
}

/* Playback fills the opaque part of the roster between scheduled_time
 * and member_index. The result offsets are consumed in reverse order. */
typedef struct {
    s32 screen_x, screen_y, timer;
    u8 byteA4, byteA5, byteA6, byteA7, byteA8, byteA9, byteAA, byteAB;
    u32 results[9];
    u8 queued, reload;
    u8 sources[12], targets[12], flags[12];
} ActorPlayback;

static inline ActorPlayback *playback(BattleRosterRecord *actor) {
    return (ActorPlayback *)actor->unknown98;
}

typedef struct {
    u16 source, replacement;
} AttackChoice;

typedef struct {
    u8 signature[8];
    u16 count;
    u8 reserved[6];
    AttackChoice choices[1];
} AttackMap;

typedef struct EffectHeader EffectHeader;
typedef struct {
    int pass, impact, poseCount, poseAt, poses[2];
} PhysicalGroup;
typedef struct {
    BattleRosterRecord *source;
    s32 action, forced, total, last, initialHP, initialMaxHP, hit, time, synthetic;
    BattleRosterRecord *target;
    s32 targetHP;
    PhysicalGroup *group;
    int repeatVisual, resultStarted;
} AttackContext;
typedef struct {
    AttackContext context;
    u32 reserved;
    EffectHeader *config;
    u8 *source, *targets, *extra;
    u32 repeat, donor;
} AttackScratch;
typedef char AttackContextSize[sizeof(AttackContext) == 60 ? 1 : -1];
extern AttackScratch lc_attack_scratch;

typedef struct {
    u8 behavior, animation, pattern, side;
    u16 mask, percent;
    u8 status, condition, chance, after, basis, shared;
    u16 after_percent;
    u8 reserved[5], visual, strikes, scaling;
    EffectHeader *effect;
    const AttackMap *map;
} AttackSettings;

/* Native battle services take ten targets. Authored attacks keep twenty
 * slots for repeated hits and terminators, bridged in attack-runtime.c. */
typedef struct {
    u8 header[9], reserved[3];
    s32 count, ids[20];
    u16 halfwords[20];
    u8 primary[20], bytes[20];
    s16 values[20];
    u8 secondary[20], padding[4];
} AttackPacket;

typedef char AttackSettingsSize[sizeof(AttackSettings) == 32 ? 1 : -1];
typedef char AttackPacketSize[sizeof(AttackPacket) == 240 ? 1 : -1];
typedef char NativePacketSize[sizeof(BattleDispatchDescriptor) == 128 ? 1 : -1];

extern const AttackSettings lc_attack_settings[];
extern const AttackRecord lc_attack_records[];
const AttackSettings *lc_rules(BattleRosterRecord *source);
void lc_attack_calculate(AttackPacket *, BattleRosterRecord *, BattleRosterRecord *,
                         BattleRosterRecord *);
void lc_attack_expanded_targets(AttackPacket *, u8, BattleRosterRecord *);

#endif
