/*
 * Strike contact during battle playback
 *
 * Turn resolution has already chosen the result and amount. Command 0x16 opens a group in
 * g_battle_command_stream. Each 0x1F queues a result on a roster actor. At contact,
 * battle_consume_strike_contact translates that result into timed commands and restores the
 * actor's saved stat block before writeback. Playback applies the queued HP changes.
 *
 * BattleImpactActor overlays a BattleRosterRecord in g_battle_scene_context. Its result
 * kind at +0xA5 selects a handler. The last payload byte at +0xAA can hold an extra effect
 * or a replacement class, depending on that kind. The two codes have different meanings.
 *
 * To tune reaction time, see the selector lengths and fixed delay of 6 in func_00224004.
 * For status timing, compare the 22-unit additions in func_00222E50 and func_00223514.
 * Class changes use 0x23 units in func_0022434C and func_002244A8 and 35 in
 * battle_schedule_and_apply_secondary_class_change. Keep the scheduling paths consistent.
 */
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/battle_callbacks.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/class_comparison.h"
#include "game/combat_evaluator.h"
#include "game/combat_selector.h"

typedef struct TerminalPosition {
    unsigned char prefix[0x1C];
    short x;
    short y;
    short z;
} TerminalPosition;

enum {
    CMD_GROUP_WAIT_ENTRY = 0x1E,
    CMD_GROUP_WAIT_END = 0x20,
    ACTOR_INDEX_BROADCAST = 0xFF,
    STREAM_MODE_BROADCAST = 0x79,
    BATTLE_FLAG_STRIKE_APPLIED = 0x2000
};

/* Save 0x28 bytes from HP at +0x20 through the modifier at +0x44. */
typedef struct BattleImpactStats {
    u32 words[8];
    u32 flags;
    u32 word44;
} BattleImpactStats;

typedef struct BattleImpactActor {
    u8 prefix[0x20];
    BattleImpactStats stats;
    u8 gap48[0x5D];
    u8 result_kind;
    u8 amount_high;
    u8 amount_low;
    u8 param_a8;
    u8 param_a9;
    u8 param_aa;
    u8 param_ab;
    /*
     * Playback pushes the newest 0x1F offset into slot 1. Slot 0 is outside the active
     * queue.
     */
    u32 command_offsets[9];
    u8 queued_count;
    u8 reload_pending;
} BattleImpactActor;

/* The short contact handlers use flags at +0x40 and scheduled time at +0x94. */
typedef struct {
    u8 unk00[0x40];
    s32 flags;
    u8 unk44[0x50];
    s32 w94;
} Msg21;

typedef struct {
    u8 b[8];
} Col222;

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

static const char D_801E6F00[8] = "NULL\n";

float func_001FF7EC(short x, short z);
s32 battle_get_session_class_selector(void);
void *battle_roster_lookup_actor(unsigned int actor_index);
void battle_command_seek_time(u32 time);
u32 battle_command_next_offset(u32 offset);
void battle_actor_write_back_record(void *actor);
void func_0025FD90(s16 frame, s16 *record, s16 *output);
u8 func_001FFBFC(void);
u8 func_001FFCC8(void);
u8 func_001FFDA4(void);
void battle_roster_write_back_members(void);
void story_event_reload_programs(void);
s32 func_0004813C(s32);
void story_event_free_programs(void);
void battle_command_insert_actor_only(s32, s32, void *);
void battle_command_insert_1_payload_word(s32, s32, void *, s32);
void battle_command_insert_2_payload_words(s32, s32, void *, s32, s32);
void battle_command_insert_3_payload_words(s32, s32, void *, s32, s32, s32);
void battle_command_insert_4_payload_words(s32 a, s32 b, void *c, s32 d, s32 e, s32 f, s32 g);
s32 battle_roster_find_actor_index(void *u);
s32 battle_count_soldiers_from_hp(s32 a, s32 b);

static void func_00223514(u8 *m, s32 a, s32 pos, s32 c);
void battle_actor_schedule_healing_contact(u8 *o, s32 a, s32 b, s32 c, u8 d);
static void func_0022390C(Msg21 *m, s32 a, s32 b, s32 c);
void battle_actor_schedule_flag_2_contact(Msg21 *m, s32 a, s32 b);
static void func_002239D8(Msg21 *m, s32 a, s32 b);
static void func_00223A38(u8 *m, s32 a, s32 b, u8 k);
static void func_002242E4(u8 *a, s32 b, s32 c, s32 d, s32 e, u8 f);
static void func_0022431C(unsigned char *actor, int argument, int time, int amount, int parameter);
static void func_0022434C(u8 *m, s32 a, s32 pos, s32 c, s32 d, s32 e);
static void func_002244A8(u8 *m, s32 a, s32 pos, s32 c, s32 e);
static void func_0022472C(Msg21 *m, s32 a, s32 b, s32 d, s32 e);

/* === Child positions and playback duration === */
/*
 * Sample height at the first child's X and Z, store its low half in both Y fields and
 * return the full truncated integer.
 */
int battle_sync_child_pair_height(TerminalPosition *first, TerminalPosition *second)
{
    int value = (int)func_001FF7EC(first->x, first->z);

    second->y = (short)value;
    first->y = (short)value;
    return value;
}

/*
 * Apply selector to a copy of the playback record. Return half the evaluator's accumulated
 * duration. A nonnull out receives marker times followed by -1, with a zero marker if none
 * occurred.
 */
inline s32 battle_evaluate_playback_length(void *record, s32 selector, s32 *out)
{
    StrikeRecord local;

    /* The five retail copy iterations each transfer four words: retain the
     * complete 0x50-byte envelope, including its final pointer word. */
    local = *(StrikeRecord *)record;
    func_001F0E64(&local.selector, selector);
    return func_001F197C(
        ((StrikeRecord *)record)->source.resource->object, &local.evaluator, out);
}

/* === Result and group conditions === */
/*
 * Return one if record qualifies for a followup under incoming_flags and the session
 * selector. Bit 0x8000 vetoes both sides. Bit 0x0400 selects side zero when set and side
 * one when clear.
 */
s32 battle_actor_allows_strike_followup(void *record, s32 incoming_flags)
{
    s32 result;
    s32 flags;
    s32 selector;
    s32 predicate;

    flags = incoming_flags;
    result = 0;
    /* Retail performs this query even when the 0x8000 flag rejects the record. */
    selector = battle_get_session_class_selector();
    if (flags & 0x8000) {
        return 0;
    }
    if (battle_actor_is_side_zero(record) != 0 && (flags & 0x400) != 0) {
        result = 1;
    }
    if (battle_actor_is_side_one(record) != 0 && (flags & 0x400) == 0) {
        result = 1;
    }
    /*
     * Negating a true comparison gives an all bits set mask. Selector zero rejects both
     * sides.
     */
    result &= 0 - (selector != 0);
    if (result != 0) {
        /*
         * Selector 0xFF tests actor bit 9. Other nonzero selectors use primary class
         * equivalence.
         */
        if (selector == 0xFF) {
            predicate = battle_actor_has_flag_9(record) != 0;
        } else {
            predicate = class_ids_are_equivalent(((BattleRosterRecord *)record)->primary_class_id.bytes.low, selector) != 0;
        }
        result &= 0 - predicate;
    }
    return result;
}

/*
 * Rewrite the delay at command_offset. In preserve mode, keep the current record due by
 * setting its delay equal to elapsed.
 */
static inline void clear_command_wait(u32 command_offset, int preserve_current)
{
    if (preserve_current && command_offset == g_battle_command_stream->cursor) {
        g_battle_command_stream->commands[command_offset + 2] = g_battle_command_stream->elapsed;
    } else {
        g_battle_command_stream->commands[command_offset + 2] = 0;
    }
}

/*
 * Once all contacts are consumed, shorten the first run of 0x1E records followed by this
 * group's 0x20. Apply preserve_current to the run and its terminator. A lone 0x20 is
 * skipped.
 */
static inline void update_group_waits(int preserve_current)
{
    u32 scan_offset;
    u32 entry_offset;

    if (g_battle_command_stream->remaining != 0) {
        return;
    }

    for (scan_offset = 0; scan_offset < (u32)g_battle_command_stream->length; scan_offset = battle_command_next_offset(scan_offset)) {
        if (g_battle_command_stream->commands[scan_offset] == CMD_GROUP_WAIT_ENTRY) {
            entry_offset = scan_offset;
            /* This scan expects a record after the last pad. */
            while (g_battle_command_stream->commands[scan_offset] == CMD_GROUP_WAIT_ENTRY) {
                scan_offset = battle_command_next_offset(scan_offset);
            }
            if (g_battle_command_stream->commands[scan_offset] == CMD_GROUP_WAIT_END &&
                g_battle_command_stream->commands[scan_offset + 3] == g_battle_command_stream->group) {
                while (g_battle_command_stream->commands[entry_offset] == CMD_GROUP_WAIT_ENTRY) {
                    clear_command_wait(entry_offset, preserve_current);
                    entry_offset = battle_command_next_offset(entry_offset);
                }
                /* The terminator carries the final part of the delay and the group ID. */
                clear_command_wait(entry_offset, preserve_current);
                break;
            }
        }
    }
}

/* === Queued contact dispatch === */
/*
 * Consume one result for actor_index at the stream's current time. Handlers use argument as
 * an extra time offset. Missing streams and empty queues do nothing. An invalid lookup
 * outside the broadcast case stops in the diagnostic loop.
 */
void battle_consume_strike_contact(s16 actor_index, s32 argument)
{
    BattleImpactActor *actor;
    BattleImpactStats saved_stats;
    u8 *command;
    int amount;

    if (g_battle_command_stream == 0) {
        return;
    }

    /* Broadcast mode can release waits without consuming an actor's result. */
    if (actor_index == ACTOR_INDEX_BROADCAST && g_battle_command_stream->mode == STREAM_MODE_BROADCAST) {
        battle_command_seek_time(g_battle_command_stream->time);
        update_group_waits(1);
        return;
    }

    actor = battle_roster_lookup_actor(actor_index);
    if (actor == 0) {
        int stopped = 0;
        int resume = 1;
        func_00023940(D_801E6F00);
        while (stopped != resume) {
        }
    }

    if (actor->queued_count == 0) {
        return;
    }

    /* Keep scheduled_time at +0x94 and the queue outside the temporary stat block. */
    saved_stats = actor->stats;
    g_battle_command_stream->wait = g_battle_command_stream->wait_limit;
    /*
     * A second queued result can overwrite the actor's payload. Recover the oldest one
     * using the count as a one-based index into the nine offset slots.
     */
    if (actor->reload_pending) {
        u32 *command_offsets = actor->command_offsets;
        command = &g_battle_command_stream->commands[command_offsets[actor->queued_count]];
        actor->result_kind = command[4];
        actor->amount_high = command[5];
        actor->amount_low = command[6];
        actor->param_a8 = command[7];
        actor->param_a9 = command[8];
        actor->param_aa = command[9];
    }

    /* Reassemble the two amount bytes. Some kinds use only one of them as a parameter. */
    amount = (actor->amount_high << 8) + actor->amount_low;
    switch (actor->result_kind) {
    case 0:
        func_002242E4((u8 *)actor, argument, g_battle_command_stream->time, amount, actor->param_a8, actor->param_aa);
        break;
    case 1:
        func_0022431C((u8 *)actor, argument, g_battle_command_stream->time, amount, actor->param_a8);
        break;
    case 2:
        battle_actor_schedule_healing_contact((u8 *)actor, argument, g_battle_command_stream->time, amount, actor->param_aa);
        break;
    case 3:
        func_0022390C((Msg21 *)actor, argument, g_battle_command_stream->time, actor->param_a8);
        break;
    case 4:
        battle_actor_schedule_flag_2_contact((Msg21 *)actor, argument, g_battle_command_stream->time);
        break;
    case 6:
        func_00223A38((u8 *)actor, argument, g_battle_command_stream->time, actor->amount_high);
        break;
    case 7:
        func_002239D8((Msg21 *)actor, argument, g_battle_command_stream->time);
        break;
    case 11:
        func_00223514((u8 *)actor, argument, g_battle_command_stream->time, actor->amount_low);
        break;
    /*
     * Mark the saved flags so the replacement remains visible to later contacts after
     * restore.
     */
    case 13:
        func_0022434C((u8 *)actor, argument, g_battle_command_stream->time, amount, actor->param_a8, actor->param_aa);
        saved_stats.flags |= BATTLE_FLAG_STRIKE_APPLIED;
        break;
    case 14:
        func_002244A8((u8 *)actor, argument, g_battle_command_stream->time, actor->amount_low, actor->param_aa);
        saved_stats.flags |= BATTLE_FLAG_STRIKE_APPLIED;
        break;
    case 15:
        func_0022472C((Msg21 *)actor, argument, g_battle_command_stream->time, actor->param_aa, amount);
        break;
    }

    /*
     * Insertions may have moved the current record. Seek before restoring HP, flags and
     * modifier for writeback.
     */
    battle_command_seek_time(g_battle_command_stream->time);
    actor->stats = saved_stats;
    battle_actor_write_back_record(actor);
    /* Even an unhandled kind consumes one actor entry and one group contact. */
    actor->queued_count--;
    g_battle_command_stream->remaining--;
    update_group_waits(0);
}

/*
 * Finish the pending source effect only when id matches the first source of 0x16. Refresh
 * child payloads across the roster and release the separate 0x20 playback check at +0x822.
 */
void battle_command_clear_pending_source_effect(s16 id) {
    s32 i;
    u32 j;
    u8 **u;
    u8 *o;
    u16 out[4];
    s16 in[12];
    if (g_battle_command_stream == ((void *)0) || g_battle_command_stream->field_822 == 0) {
        return;
    }
    if (g_battle_command_stream->field_821 != id) {
        return;
    }
    for (i = 0; i < 20; i++) {
        u = battle_roster_lookup_actor(i);
        if (battle_actor_is_absent_or_has_flag_0(u) != 0) {
            continue;
        }
        for (j = 0; j < 3; j++) {
            o = u[j];
            if (o != ((void *)0)) {
                in[0] = o[0x37];
                in[1] = o[0x38];
                in[2] = o[0x39];
                in[3] = o[0x3A];
                in[5] = o[0x3B];
                in[6] = o[0x3C];
                in[7] = o[0x3D];
                func_0025FD90(o[0x36], in, (s16 *)out);
                o[0x3B] = out[0];
                o[0x3C] = out[1];
                o[0x3D] = out[2];
                o[0x38] = func_001FFBFC();
                o[0x39] = func_001FFCC8();
                o[0x3A] = func_001FFDA4();
                o[0x36] = 0;
                o[0x37] = 10;
            }
        }
        /* Mirror the first child's eight bytes into each attached extra object. */
        if (u[6] != ((void *)0)) {
            *(Col222 *)(u[6] + 0x36) = *(Col222 *)(u[0] + 0x36);
        }
        if (u[7] != ((void *)0)) {
            *(Col222 *)(u[7] + 0x36) = *(Col222 *)(u[0] + 0x36);
        }
    }
    g_battle_command_stream->field_822 = 0;
}

/* === Playback and event queries === */
/*
 * Return selector duration from primary child zero's record at +0x44 without collecting
 * markers.
 */
static inline s32 playback_length(void *actor_bytes, s32 selector)
{
    BattleRosterRecord *actor = actor_bytes;
    StrikeChild *child = actor->primary_children[0];
    StrikeRecord *record = &child->record;
    StrikeRecord copy = *record;
    func_001F0E64(&copy.selector, selector);
    return func_001F197C(record->source.resource->object, &copy.evaluator, 0);
}

/*
 * Write back roster members, evaluate story event request 0x10 and free the programs before
 * returning the flags.
 */
static inline u32 read_strike_flags(void)
{
    u32 flags;
    battle_roster_write_back_members();
    story_event_reload_programs();
    flags = func_0004813C(0x10);
    story_event_free_programs();
    return flags;
}

/*
 * Apply the same side, veto and class tests as battle_actor_allows_strike_followup. Local
 * callers also require nonzero flags.
 */
static inline s32 allows_followup(u8 *actor, u32 flags)
{
    s32 allowed = 0;
    s32 class_id = battle_get_session_class_selector();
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

/* === Extra effects and status contacts === */
/*
 * Schedule the extra effect kind on actor starting at time and return the resulting end
 * time. Codes 3, 8 and 4 set masks 0x02, 0x08 and 0x04 respectively. Each finishes its main
 * sequence with 0x2C.
 */
static s32 func_00222E50(u8 *actor, s32 time, u8 kind)
{
    u32 flags;

    switch (kind) {
    case 3:
        battle_command_insert_1_payload_word(0x23, time, actor, 0xFF);
        time += playback_length(actor, 0x26);
        /*
         * Add 22 after selector 0x26. A qualifying result extends the sequence by selector
         * 0x24.
         */
        time += 0x16;
        ((BattleRosterRecord *)actor)->battle_flags |= 2;
        battle_command_insert_actor_only(0x2C, time, actor);
        flags = read_strike_flags();
        if (flags && allows_followup(actor, flags)) {
            battle_command_insert_2_payload_words(0x1D, time, actor, 0xFF, 0x24);
            return time + playback_length(actor, 0x24);
        }
        return time;
    case 8:
        battle_command_insert_3_payload_words(0x1A, time, actor, 0xFF, 0, 0);
        time += playback_length(actor, 0x20);
        ((BattleRosterRecord *)actor)->battle_flags |= 8;
        battle_command_insert_actor_only(0x2C, time, actor);
        return time;
    case 4:
        battle_command_insert_1_payload_word(0x25, time, actor, 0xFF);
        time += playback_length(actor, 0x22);
        ((BattleRosterRecord *)actor)->battle_flags |= 4;
        battle_command_insert_actor_only(0x2C, time, actor);
        return time;
    case 10:
        battle_command_insert_1_payload_word(0x27, time, actor, 0xFF);
        ((BattleRosterRecord *)actor)->battle_flags |= 0x10;
        break;
    /* Commands 0x29 and 0x2A change the accumulated stat modifier during playback. */
    case 5:
        battle_command_insert_1_payload_word(0x29, time, actor, 0xFF);
        break;
    case 6:
        battle_command_insert_1_payload_word(0x2A, time, actor, 0xFF);
        break;
    case 11:
        battle_command_insert_1_payload_word(0x2B, time, actor, 0xFF);
        /*
         * Play only the first applicable recovery, then clear all five bits covered by
         * 0x3E.
         */
        if (battle_actor_has_flag_1(actor)) {
            battle_command_insert_1_payload_word(0x24, time, actor, 0xFF);
            time += playback_length(actor, 0x27);
            time += 0x16;
            battle_command_insert_actor_only(0x2C, time, actor);
        } else if (battle_actor_has_flag_3(actor)) {
            battle_command_insert_1_payload_word(0x1B, time, actor, 0xFF);
            time += playback_length(actor, 0x21);
        } else if (battle_actor_has_flag_2(actor)) {
            battle_command_insert_1_payload_word(0x26, time, actor, 0xFF);
            time += playback_length(actor, 0x23);
        } else if (battle_actor_has_flag_4(actor)) {
            battle_command_insert_1_payload_word(0x28, time, actor, 0xFF);
        }
        ((BattleRosterRecord *)actor)->battle_flags &= ~0x3E;
        return time;
    case 2:
        break;
    }
    /*
     * Codes 10, 5, 6, 2 and unhandled values share this tail. Bit 3 takes priority over bit
     * 2 when bit 1 is clear.
     */
    if (!battle_actor_has_flag_1(actor)) {
        if (battle_actor_has_flag_3(actor)) {
            battle_command_insert_2_payload_words(0x1D, time, actor, 0xFF, 0x20);
            time += playback_length(actor, 0x20);
        } else if (battle_actor_has_flag_2(actor)) {
            battle_command_insert_2_payload_words(0x1D, time, actor, 0xFF, 0x22);
            time += playback_length(actor, 0x22);
        }
    }
    return time;
}

/*
 * Kind 11 sends 0x0C at pos with amount 0xFFFF and parameter c. Playback skips HP loss for
 * this sentinel. When battle_actor_has_flag_1 is clear, include offset a in the first delay, set mask 2
 * and test the followup. No scheduled_time is stored here.
 */
static void func_00223514(u8 *m, s32 a, s32 pos, s32 c) {
    u32 f;
    if (battle_actor_has_flag_1(m) == 0) {
        battle_command_insert_4_payload_words(0xC, pos, m, 0xFF, 0xFF, 0xFF, c & 0xFF);
        pos += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x11, 0) + a;
        battle_command_insert_1_payload_word(0xD, pos, m, 0xFF);
        pos += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x12, 0);
        battle_command_insert_1_payload_word(0x23, pos, m, 0xFF);
        pos += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x26, 0);
        pos += 0x16;
        ((BattleRosterRecord *)m)->battle_flags |= 2;
        battle_command_insert_actor_only(0x2C, pos, m);
        f = read_strike_flags();
        if (f != 0 && allows_followup(m, f)) {
            battle_command_insert_2_payload_words(0x1D, pos, m, 0xFF, 0x24);
            /* The duration is evaluated but discarded on this path. */
            battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x24, 0);
        }
    } else {
        battle_command_insert_4_payload_words(0xC, pos, m, 0xFF, 0xFF, 0xFF, c & 0xFF);
    }
}

/*
 * Kind 2 queues amount c for actor o at b. Playback limits the actual gain with
 * battle_actor_limit_hp_gain. At b + a queue 0x19 and store the end of extra effect d.
 */
void battle_actor_schedule_healing_contact(u8 *o, s32 a, s32 b, s32 c, u8 d) {
    s32 e;
    battle_command_insert_3_payload_words(0x18, b, o, 0xFF, c >> 8, c & 0xFF);
    e = b + a;
    battle_command_insert_1_payload_word(0x19, e, o, 0xFF);
    ((BattleRosterRecord *)o)->scheduled_time = func_00222E50(o, e, d);
}

/*
 * Kind 3 sets mask 8 on m and ends at b + a. Command 0x1A carries the low bytes of b + 100
 * and c.
 */
static void func_0022390C(Msg21 *m, s32 a, s32 b, s32 c) {
    battle_command_insert_3_payload_words(0x1A, b, m, 0xFF, b + 100, c);
    m->w94 = b + a;
    m->flags |= 8;
}

/* Kind 4 queues 0x25 at b, sets bit 2 on m and ends at b + a. */
void battle_actor_schedule_flag_2_contact(Msg21 *m, s32 a, s32 b) {
    battle_command_insert_1_payload_word(0x25, b, m, 0xFF);
    m->w94 = b + a;
    m->flags |= 4;
}

/* Kind 7 sets mask 0x10 on m and ends at b + a. Playback of 0x27 recalculates stats. */
static void func_002239D8(Msg21 *m, s32 a, s32 b) {
    battle_command_insert_1_payload_word(0x27, b, m, 0xFF);
    m->w94 = b + a;
    m->flags |= 0x10;
}

/*
 * Kind 6 passes the high amount byte k to 0x11 at b. Store b + a plus the durations of
 * selectors 0x19 and 0x1A as the actor's end time.
 */
static void func_00223A38(u8 *m, s32 a, s32 b, u8 k) {
    battle_command_insert_2_payload_words(0x11, b, m, 0xFF, k);
    b += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x19, 0) + a;
    battle_command_insert_1_payload_word(0x12, b, m, 0xFF);
    b += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x1A, 0);
    ((BattleRosterRecord *)m)->scheduled_time = b;
}

/* === Damage and defeat === */
/*
 * Finish a surviving actor's reaction at pos. A hit uses selector 0x12 and the alternate
 * response uses 0x1A unless 0x2C replaces both. Include extra or the applicable status pose
 * in scheduled_time.
 */
static void func_00223B78(u8 *m, s32 pos, s32 hit, u8 extra) {
    if (battle_actor_has_flag_1(m) == 0) {
        battle_command_insert_1_payload_word(hit ? 0xD : 0x12, pos, m, 0xFF);
        pos += battle_evaluate_playback_length(*(u8 **)m + 0x44, hit ? 0x12 : 0x1A, 0);
    } else {
        battle_command_insert_actor_only(0x2C, pos, m);
    }
    if (extra != 0) {
        pos = func_00222E50(m, pos, extra);
    } else if (battle_actor_has_flag_1(m) == 0) {
        if (battle_actor_has_flag_3(m) != 0) {
            battle_command_insert_2_payload_words(0x1D, pos, m, 0xFF, 0x20);
            pos += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x20, 0);
        } else if (battle_actor_has_flag_2(m) != 0) {
            battle_command_insert_2_payload_words(0x1D, pos, m, 0xFF, 0x22);
            pos += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x22, 0);
        }
    }
    ((BattleRosterRecord *)m)->scheduled_time = pos;
}

/*
 * Mark m defeated for the result query at pos. An allowed selector 0x24 exits without
 * setting scheduled_time. Otherwise the extra code kind chooses a command pair separated by
 * selector 0x1D's duration.
 */
static void func_00223D9C(u8 *m, s32 pos, u8 kind) {
    s32 f;
    s32 n;
    ((BattleRosterRecord *)m)->hp = 0;
    /* Clear bits 1 through 5 and retain the other flags while setting bit 0. */
    ((BattleRosterRecord *)m)->battle_flags = (((BattleRosterRecord *)m)->battle_flags & ~0x3EU) | 1;
    f = read_strike_flags();
    if (f != 0 && allows_followup(m, f)) {
        battle_command_insert_2_payload_words(0x1D, pos, m, 0xFF, 0x24);
        battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x24, 0);
        return;
    }
    n = battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x1D, 0);
    /* Here the extra code alone selects 0x30 and 0x31. */
    if (kind == 7) {
        battle_command_insert_1_payload_word(0x30, pos, m, 0xFF);
        battle_command_insert_1_payload_word(0x31, pos + n, m, 0xFF);
    } else {
        battle_command_insert_1_payload_word(0x13, pos, m, 0xFF);
        battle_command_insert_1_payload_word(0x14, pos + n, m, 0xFF);
    }
    ((BattleRosterRecord *)m)->scheduled_time = pos + n;
}

/*
 * Schedule damage at time with the supplied amount and parameter. Mode g selects hit or
 * alternate reaction. Add argument to its duration unless the fixed delay applies. Use f
 * for the survivor's extra effect or the defeat sequence. The local callers pass zero for
 * both optional controls h and k.
 */
static void func_00224004(u8 *actor, s32 argument, s32 time, s32 amount, s32 parameter, u8 f, s32 g, s32 h, s32 k) {
    s32 delay;
    s32 before;
    s32 after;
    s32 bits;
    if (battle_actor_has_flag_1(actor) == 0) {
        delay = battle_evaluate_playback_length(*(u8 **)actor + 0x44, g ? 0x11 : 0x19, 0) + argument;
        if (g == 0) {
            battle_command_insert_4_payload_words(0x10, time, actor, 0xFF, amount >> 8, amount & 0xFF, parameter);
        } else {
            /*
             * A nonzero k substitutes 0x32. A nonzero h adds effect 0x5D using the current
             * source.
             */
            battle_command_insert_4_payload_words(k ? 0x32 : 0xC, time, actor, 0xFF,
                amount >> 8, amount & 0xFF, parameter);
            if (h) {
                battle_command_insert_4_payload_words(0x17, time, 0, 0x5D, parameter,
                    g_battle_command_stream->field_821, battle_roster_find_actor_index(actor));
            }
        }
    } else {
        /* This branch ignores the contact offset and uses the same delay for both modes. */
        delay = 6;
        battle_command_insert_4_payload_words(k ? 0x32 : 0xC, time, actor, 0xFF,
            amount >> 8, amount & 0xFF, parameter);
        if (h) {
            battle_command_insert_4_payload_words(0x17, time, 0, 0x5D, parameter,
                g_battle_command_stream->field_821, battle_roster_find_actor_index(actor));
        }
    }
    /*
     * Only strictly smaller amounts leave HP. For grouped actors, test the counts on both
     * sides of the subtraction before scheduling the survivor response.
     */
    if (battle_actor_secondary_class_is_one(actor)) {
        if (amount < ((BattleRosterRecord *)actor)->hp) {
            after = battle_count_soldiers_from_hp(((BattleRosterRecord *)actor)->hp - amount,
                ((BattleRosterRecord *)actor)->max_hp);
            before = battle_count_soldiers_from_hp(((BattleRosterRecord *)actor)->hp,
                ((BattleRosterRecord *)actor)->max_hp);
            ((BattleRosterRecord *)actor)->hp -= amount;
            if (before != after) {
                /*
                 * XOR the low bit masks to identify lost children. A drop from three to one
                 * gives 0x06.
                 */
                bits = ((1 << before) - 1) ^ ((1 << after) - 1);
                battle_command_insert_1_payload_word(0x13, time + delay, actor, bits);
                delay += battle_evaluate_playback_length(*(u8 **)actor + 0x44, 0x1D, 0);
                battle_command_insert_1_payload_word(0x15, time + delay, actor, bits);
            }
            if (after != 0) {
                func_00223B78(actor, time + delay, g, f);
            }
        } else {
            func_00223D9C(actor, time + delay, f);
        }
    } else if (amount < ((BattleRosterRecord *)actor)->hp) {
        ((BattleRosterRecord *)actor)->hp -= amount;
        func_00223B78(actor, time + delay, g, f);
    } else {
        func_00223D9C(actor, time + delay, f);
    }
}

/*
 * Kind 0 takes actor a, delay offset b, time c, amount d, parameter e and extra f into the
 * hit path.
 */
static void func_002242E4(u8 *a, s32 b, s32 c, s32 d, s32 e, u8 f) {
    func_00224004(a, b, c, d, e, f, 1, 0, 0);
}

/*
 * Kind 1 uses the supplied amount directly. Turn resolution already reduced it, and this
 * response passes no extra effect.
 */
static void func_0022431C(unsigned char *actor, int argument, int time, int amount, int parameter)
{
    func_00224004(actor, argument, time, amount, parameter, 0, 0, 0, 0);
}

/* === Class replacement and other responses === */
/*
 * Kind 13 waits until the latest actor marked 0x2000, starting at pos. Apply hit amount c
 * and parameter d to m with offset a, then schedule replacement class e from the resulting
 * actor time.
 */
static void func_0022434C(u8 *m, s32 a, s32 pos, s32 c, s32 d, s32 e) {
    BattleRosterRecord *busy[6];
    s32 n = 0;
    s32 i;
    BattleRosterRecord *u;
    s32 line;
    BattleSceneContext *base;
    ((BattleRosterRecord *)m)->scheduled_time = pos;
    /*
     * Both replacement paths scan 20 actors but have only six busy slots. Neither bounds
     * the append by the array size.
     */
    for (i = 0; i < 20; i++) {
        u = &g_battle_scene_context->roster[i];
        if (u->battle_flags & 0x2000) {
            busy[n++] = u;
        }
    }
    for (i = 0; i < n; i++) {
        s32 t = busy[i]->scheduled_time;
        if (((BattleRosterRecord *)m)->scheduled_time < t) {
            ((BattleRosterRecord *)m)->scheduled_time = t;
        }
    }
    if (pos < ((BattleRosterRecord *)m)->scheduled_time) {
        pos = ((BattleRosterRecord *)m)->scheduled_time;
    }
    func_00224004(m, a, pos, c, d, 0, 1, 0, 0);
    line = ((BattleRosterRecord *)m)->scheduled_time;
    i = 0;
    base = g_battle_scene_context;
    /*
     * Reserve the first slot with both class words zero. Exhausting the scan would pass
     * index 20 to the commands below.
     */
    for (; i < 20; i++) {
        u = &base->roster[i];
        if (u->primary_class_id.word == 0 && u->secondary_class_id.word == 0) {
            u->secondary_class_id.word = 1;
            break;
        }
    }
    /* Command 0x39 starts the change and 0x3A completes it 35 units later. */
    battle_command_insert_2_payload_words(0x39, line, m, e, i);
    battle_command_insert_1_payload_word(0x3A, line + 0x23, m, i);
    ((BattleRosterRecord *)m)->scheduled_time = line + 0x23;
}

/*
 * Kind 14 uses amount 0xFFFF with parameter c. If battle_actor_has_flag_1 is clear, raise pos to the
 * latest marked actor time first. After the sentinel at pos, wait for selectors 0x11 and
 * 0x12 plus a, then queue class e on m. Otherwise emit just the sentinel at the original
 * pos.
 */
static void func_002244A8(u8 *m, s32 a, s32 pos, s32 c, s32 e) {
    BattleRosterRecord *busy[6];
    s32 n;
    s32 i;
    BattleRosterRecord *u;
    BattleSceneContext *base;
    s32 line;
    if (battle_actor_has_flag_1(m) == 0) {
        n = 0;
        ((BattleRosterRecord *)m)->scheduled_time = pos;
        for (i = 0; i < 20; i++) {
            u = &g_battle_scene_context->roster[i];
            if (u->battle_flags & 0x2000) {
                busy[n++] = u;
            }
        }
        for (i = 0; i < n; i++) {
            s32 t = busy[i]->scheduled_time;
            if (((BattleRosterRecord *)m)->scheduled_time < t) {
                ((BattleRosterRecord *)m)->scheduled_time = t;
            }
        }
        if (pos < ((BattleRosterRecord *)m)->scheduled_time) {
            pos = ((BattleRosterRecord *)m)->scheduled_time;
        }
        battle_command_insert_4_payload_words(0xC, pos, m, 0xFF, 0xFF, 0xFF, c);
        line = pos + (battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x11, 0) + a);
        battle_command_insert_1_payload_word(0xD, line, m, 0xFF);
        line += battle_evaluate_playback_length(*(u8 **)m + 0x44, 0x12, 0);
        base = g_battle_scene_context;
        for (i = 0; i < 20; i++) {
            u = &base->roster[i];
            if (u->primary_class_id.word == 0 && u->secondary_class_id.word == 0) {
                /*
                 * A nonzero secondary word keeps another pending replacement from reserving
                 * this slot.
                 */
                u->secondary_class_id.word = 1;
                break;
            }
        }
        battle_command_insert_2_payload_words(0x39, line, m, e, i);
        battle_command_insert_1_payload_word(0x3A, line + 0x23, m, i);
        ((BattleRosterRecord *)m)->scheduled_time = line + 0x23;
        return;
    }
    /* The short path sends only the sentinel, without reserving a slot or updating time. */
    battle_command_insert_4_payload_words(0xC, pos, m, 0xFF, 0xFF, 0xFF, c);
}

/*
 * Kind 15 emits 0x36 at b with extra d and the high and low bytes of e. Set m's scheduled
 * time to b + a.
 */
static void func_0022472C(Msg21 *m, s32 a, s32 b, s32 d, s32 e) {
    battle_command_insert_3_payload_words(0x36, b, m, d, e >> 8, e & 0xFF);
    m->w94 = b + a;
}
