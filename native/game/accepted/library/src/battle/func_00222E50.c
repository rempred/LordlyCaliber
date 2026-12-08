#include "common/types.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/class_comparison.h"
#include "game/combat_evaluator.h"
#include "game/combat_selector.h"

typedef struct {
    u8 prefix[0x40];
    void *object;
} StrikeResource;

typedef union {
    struct {
        u32 words[19];
        StrikeResource *resource;
    } source;
    Func001F0E64Record selector;
    Func001F197CState evaluator;
} StrikeRecord;

typedef struct {
    u8 prefix[0x44];
    StrikeRecord record;
} StrikeChild;

extern void battle_roster_write_back_members(void);
extern void func_00048294(void);
extern s32 func_0004813C(s32);
extern void func_000466f4(void);
extern s32 func_0020BF98(void);
extern void func_0021D200(s32, s32, void *);
extern void func_0021D230(s32, s32, void *, s32);
extern void func_0021D25C(s32, s32, void *, s32, s32);
extern void func_0021D28C(s32, s32, void *, s32, s32, s32);

static inline s32 playback_length(void *actor_bytes, s32 selector)
{
    BattleRosterRecord *actor = actor_bytes;
    StrikeChild *child = actor->primary_children[0];
    StrikeRecord *record = &child->record;
    StrikeRecord copy = *record;
    func_001F0E64(&copy.selector, selector);
    return func_001F197C(record->source.resource->object, &copy.evaluator, 0);
}

static inline u32 read_strike_flags(void)
{
    u32 flags;
    battle_roster_write_back_members();
    func_00048294();
    flags = func_0004813C(0x10);
    func_000466f4();
    return flags;
}

static inline s32 allows_followup(u8 *actor, u32 flags)
{
    s32 allowed = 0;
    s32 class_id = func_0020BF98();
    if (flags & 0x8000)
        return 0;
    if (battle_actor_is_side_zero(actor) && (flags & 0x400))
        allowed = 1;
    if (battle_actor_is_side_one(actor) && !(flags & 0x400))
        allowed = 1;
    if (class_id == 0)
        allowed = 0;
    if (allowed) {
        if (class_id == 0xFF) {
            if (!battle_actor_has_flag_9(actor))
                allowed = 0;
        } else if (!class_ids_are_equivalent(((BattleRosterRecord *)actor)->primary_class_id.bytes.low, class_id)) {
            allowed = 0;
        }
    }
    return allowed;
}

s32 func_00222E50(u8 *actor, s32 time, u8 kind)
{
    u32 flags;

    switch (kind) {
    case 3:
        func_0021D230(0x23, time, actor, 0xFF);
        time += playback_length(actor, 0x26);
        time += 0x16;
        ((BattleRosterRecord *)actor)->battle_flags |= 2;
        func_0021D200(0x2C, time, actor);
        flags = read_strike_flags();
        if (flags && allows_followup(actor, flags)) {
            func_0021D25C(0x1D, time, actor, 0xFF, 0x24);
            return time + playback_length(actor, 0x24);
        }
        return time;
    case 8:
        func_0021D28C(0x1A, time, actor, 0xFF, 0, 0);
        time += playback_length(actor, 0x20);
        ((BattleRosterRecord *)actor)->battle_flags |= 8;
        func_0021D200(0x2C, time, actor);
        return time;
    case 4:
        func_0021D230(0x25, time, actor, 0xFF);
        time += playback_length(actor, 0x22);
        ((BattleRosterRecord *)actor)->battle_flags |= 4;
        func_0021D200(0x2C, time, actor);
        return time;
    case 10:
        func_0021D230(0x27, time, actor, 0xFF);
        ((BattleRosterRecord *)actor)->battle_flags |= 0x10;
        break;
    case 5:
        func_0021D230(0x29, time, actor, 0xFF);
        break;
    case 6:
        func_0021D230(0x2A, time, actor, 0xFF);
        break;
    case 11:
        func_0021D230(0x2B, time, actor, 0xFF);
        if (battle_actor_has_flag_1(actor)) {
            func_0021D230(0x24, time, actor, 0xFF);
            time += playback_length(actor, 0x27);
            time += 0x16;
            func_0021D200(0x2C, time, actor);
        } else if (battle_actor_has_flag_3(actor)) {
            func_0021D230(0x1B, time, actor, 0xFF);
            time += playback_length(actor, 0x21);
        } else if (battle_actor_has_flag_2(actor)) {
            func_0021D230(0x26, time, actor, 0xFF);
            time += playback_length(actor, 0x23);
        } else if (battle_actor_has_flag_4(actor)) {
            func_0021D230(0x28, time, actor, 0xFF);
        }
        ((BattleRosterRecord *)actor)->battle_flags &= ~0x3E;
        return time;
    case 2:
        break;
    }
    if (!battle_actor_has_flag_1(actor)) {
        if (battle_actor_has_flag_3(actor)) {
            func_0021D25C(0x1D, time, actor, 0xFF, 0x20);
            time += playback_length(actor, 0x20);
        } else if (battle_actor_has_flag_2(actor)) {
            func_0021D25C(0x1D, time, actor, 0xFF, 0x22);
            time += playback_length(actor, 0x22);
        }
    }
    return time;
}
