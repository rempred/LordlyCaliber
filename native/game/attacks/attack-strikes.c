/* Playback storage for authored repeated spells. Calculation still belongs to
 * the accepted battle producers; each native visual impact consumes one of
 * their result commands through the original battle callback. */
#include "battle-state.h"
extern const u32 lc_round_mode_call;
int battle_present_secondary_status(BattleRosterRecord *, int, int);
#define CONTINUATION (1u << 31)
void lc_original_visual_impact(int, int);
u32 battle_command_next_offset(u32);
enum { STRIKE_LIMIT = 18, RESULT_LIMIT = 36 };
typedef struct {
    BattleCommandStream *stream;
    int enabled;
    u32 sharedImpactTargets;
    u8 sources[20], targets[20], flags[20];
    u8 count[20], next[20];
    u32 results[20][RESULT_LIMIT];
    BattleCommandStream *afterStream;
    u32 after[20];
    int afterCount;
} StrikePlayback;
typedef struct {
    union {
        StrikePlayback playback;
        u8 reserved[4096];
    } state;
    u8 *lists[4];
    u32 next;
} StrikeState;
extern StrikeState lc_strike_state;
#define PLAY (&lc_strike_state.state.playback)
/* Reserved by both exporters and previews. Never change actor record layout. */
typedef char strike_storage_fits[(sizeof(StrikePlayback) <= 4096) ? 1 : -1];
static void lc_deliver_after(u32, int);
static void lc_flush_after(int);

int lc_strike_command(u8 *command) {
    u8 *sources = command + 5, *targets = sources, *flags;
    int i, n, repeated;
    while (*targets != 255)
        ++targets;
    ++targets;
    flags = targets;
    while (*flags != 255)
        ++flags;
    ++flags;
    PLAY->enabled = 0;
    PLAY->sharedImpactTargets = 0;
    PLAY->afterStream = g_battle_command_stream;
    PLAY->afterCount = 0;
    if (targets[0] == 255)
        return 0;
    repeated = (flags[0] & 128) != 0;
    PLAY->stream = g_battle_command_stream;
    PLAY->enabled = 1;
    for (i = 0; i < 20; i++) {
        PLAY->sources[i] = PLAY->targets[i] = PLAY->flags[i] = 255;
        PLAY->count[i] = PLAY->next[i] = 0;
    }
    for (i = 0; i < 19 && sources[i] != 255; i++)
        PLAY->sources[i] = sources[i];
    for (n = 0; n < STRIKE_LIMIT && targets[n] != 255; n++) {
        PLAY->targets[n] = targets[n];
        PLAY->flags[n] = flags[n];
    }
    return repeated;
}
void lc_strike_end(void) {
    PLAY->enabled = 0;
    lc_flush_after(1);
}
int lc_strike_round_mode(void) {
    /* Keep the authenticated round-mode call in the original owner as the
     * compatibility indirection. Custom encounter export can replace that
     * call; the battle entry hook leaves the rest of the owner intact. */
    u32 region = ((u32)&lc_round_mode_call + 4) & 0xf0000000u;
    u32 target = region | ((lc_round_mode_call & 0x03ffffffu) << 2);
    return ((int (*)(void))target)();
}
u8 *lc_strike_sources(void) {
    return PLAY->sources;
}
u8 *lc_strike_targets(void) {
    return PLAY->targets;
}
u8 *lc_strike_flags(void) {
    return PLAY->flags;
}
void lc_strike_share_first_impact(const u8 *targets, u32 mask) {
    int i;
    /* Preview submissions and auxiliary visuals do not own this result list. */
    if (!mask || !PLAY->enabled || PLAY->stream != g_battle_command_stream || targets[1] == 255)
        return;
    for (i = 0; i <= STRIKE_LIMIT && targets[i] == PLAY->targets[i]; i++)
        if (targets[i] == 255) {
            PLAY->sharedImpactTargets = mask;
            return;
        }
}
/* Preview submission has no battle command stream, but uses the same driver. */
void lc_strike_visual_list(u8 *targets) {
    u32 at = lc_strike_state.next & 3;
    lc_strike_state.lists[at] = targets;
    lc_strike_state.next = at + 1;
}
int lc_strike_is_list(u8 *targets) {
    int i;
    for (i = 0; i < 4; i++)
        if (lc_strike_state.lists[i] == targets)
            return 1;
    return 0;
}
int lc_strike_result(void *actor, u32 cursor) {
    u32 index = ((u32)actor - (u32)g_battle_scene_context->roster) / sizeof(BattleRosterRecord);
    u8 *command;
    int i;
    command = g_battle_command_stream->commands + cursor;
    /* Authored drain/recoil have no guaranteed caster contact in the chosen
     * visual. Keep them out of the actor's native impact queue and deliver
     * once after the main contacts (or at their own time for physical actions).
     * Bit6 is private; native result kinds occupy only the low four bits. */
    if (command[4] & 64) {
        if (PLAY->afterStream != g_battle_command_stream) {
            PLAY->afterStream = g_battle_command_stream;
            PLAY->afterCount = 0;
        }
        if (!(command[4] & 16) && stream_tail()->field_822) {
            if (PLAY->afterCount < 20)
                PLAY->after[PLAY->afterCount++] = cursor;
        } else
            lc_deliver_after(cursor, 1);
        return 1;
    }
    if (!PLAY->enabled || PLAY->stream != g_battle_command_stream || index >= 20)
        return 0;
    for (i = 0; i < STRIKE_LIMIT && PLAY->targets[i] != 255; i++)
        if (PLAY->targets[i] == index)
            break;
    if (i == STRIKE_LIMIT || PLAY->targets[i] == 255)
        return 0;
    command = PLAY->stream->commands + cursor;
    /* At most18 hits plus secondary/attacker results. Preserve order, including
     * multiple results referring to the same actor; no deduplication. */
    if (PLAY->count[index] < RESULT_LIMIT)
        PLAY->results[index][PLAY->count[index]++] =
            cursor | ((command[4] & 128) ? CONTINUATION : 0);
    command[4] &= 127;
    return 1;
}
static void lc_complete_visual_impact(int id, int kind) {
    BattleCommandStream *stream = g_battle_command_stream;
    BattleRosterRecord *actor;
    u32 cursor, offset, length, prior, missing, run, next, savedFlags;
    int reserved = 0, statusKind = -1;
    int pending = stream ? stream_tail()->remaining : 0;
    /* A custom secondary command may have overwritten the actor's parameter
     * bytes after its first result was queued. Reload that queued result just
     * as the native consumer already does for a multi-result actor. */
    if (stream && id >= 0 && id < 20) {
        actor = &g_battle_scene_context->roster[id];
        if (playback(actor)->queued > 0 && playback(actor)->queued <= 8) {
            offset = playback(actor)->results[playback(actor)->queued];
            if (offset < stream_tail()->length && stream->commands[offset] == 0x1f) {
                playback(actor)->reload = 1;
                /* An effect longer than its predicted wait can still deliver
                 * impacts while the completion barrier is active. Leave room
                 * before that barrier for the native presentation commands
                 * inserted at this impact's time, rather than seeking past it. */
                cursor = stream_tail()->cursor;
                if (cursor < stream_tail()->length && stream->commands[cursor] == 0x20 &&
                    stream_tail()->field_822 && stream->commands[cursor + 2] < 255 &&
                    stream->elapsed == stream->commands[cursor + 2])
                    ++stream->commands[cursor + 2];
                if (pending == 1 && PLAY->afterStream == stream && PLAY->afterCount) {
                    reserved = PLAY->afterCount;
                    stream_tail()->remaining += reserved;
                }
                if (stream->commands[offset + 4] & 32) {
                    /* Native secondary-status presentation writer (US Rev 0
                     * battle RAM 801DFB80). Preserve playback state like the
                     * original impact consumer, and use its no-op result kind
                     * for queue/clock completion without a zero-heal popup. */
                    statusKind = stream->commands[offset + 4];
                    savedFlags = actor->battle_flags;
                    actor->battle_flags = (savedFlags & ~0x3eU) | stream->commands[offset + 5];
                    /* Some primary reactions (petrification in particular)
                     * finish after contact. Queue the secondary after that
                     * reaction, not before its delayed state command. */
                    prior = actor->scheduled_time;
                    if (prior < stream->time)
                        prior = stream->time;
                    battle_present_secondary_status(actor, prior, stream->commands[offset + 9]);
                    actor->battle_flags = savedFlags;
                    stream->commands[offset + 4] = 5;
                }
            }
        }
    }
    lc_original_visual_impact(id, kind);
    if (statusKind >= 0)
        stream->commands[offset + 4] = (u8)statusKind;
    if (reserved && stream == g_battle_command_stream) {
        if (stream_tail()->remaining == reserved)
            lc_flush_after(0);
        else
            stream_tail()->remaining -= reserved;
    }
    if (!stream || stream != g_battle_command_stream || !pending || stream_tail()->remaining)
        return;
    cursor = stream_tail()->cursor;
    length = stream_tail()->length;
    if (cursor >= length)
        return;
    /* Clearing a whole run of wait markers also erases completed 255-tick
     * chunks. Restore their elapsed contribution before the current cursor,
     * or a later native absolute-time seek can jump into the next attack. */
    offset = 0;
    run = length;
    while (offset < length) {
        if (stream->commands[offset] == 0x1e) {
            if (run == length)
                run = offset;
        } else {
            if (stream->commands[offset] == 0x20 &&
                stream->commands[offset + 3] == stream_tail()->group)
                break;
            run = length;
        }
        next = battle_command_next_offset(offset);
        if (next <= offset || next >= length)
            break;
        offset = next;
    }
    /* Include any ordinary commands before the seek position as well. */
    offset = 0;
    prior = 0;
    while (offset < cursor) {
        prior += stream->commands[offset + 2];
        next = battle_command_next_offset(offset);
        if (next <= offset || next >= length)
            break;
        offset = next;
    }
    missing = stream->time - stream->elapsed;
    if (missing >= prior && run < cursor) {
        missing -= prior;
        while (run < cursor && missing && stream->commands[run] == 0x1e) {
            if (!stream->commands[run + 2]) {
                stream->commands[run + 2] = (u8)(missing > 255 ? 255 : missing);
                missing -= stream->commands[run + 2];
            }
            next = battle_command_next_offset(run);
            if (next <= run || next >= length)
                break;
            run = next;
        }
    }
    /* The native final contact seeks to the current playback time, then clears
     * this group's wait delays. If contact arrives partway through the wait,
     * its elapsed clock can no longer equal the new zero delay. Retain the
     * elapsed portion, as the native special-visual path does. This releases
     * the wait on the next tick without desynchronizing future absolute-time
     * seeks. The separate visual-active barrier still owns effect completion. */
    if ((stream->commands[cursor] == 0x1e || stream->commands[cursor] == 0x20) &&
        stream->commands[cursor + 2] == 0 && stream->elapsed < 256)
        stream->commands[cursor + 2] = (u8)stream->elapsed;
}
static void lc_deliver_after(u32 offset, int isolated) {
    BattleCommandStream *stream = g_battle_command_stream;
    u8 *command = stream->commands + offset;
    BattleRosterRecord *actor;
    u32 cursor, clock, total, head;
    int pending, queued, reload, kind, id;
    if (offset >= stream_tail()->length || command[0] != 0x1f)
        return;
    id = command[3];
    if (id >= 20)
        return;
    actor = &g_battle_scene_context->roster[id];
    head = playback(actor)->results[1];
    queued = playback(actor)->queued;
    reload = playback(actor)->reload;
    cursor = stream_tail()->cursor;
    clock = stream->elapsed;
    total = stream->time;
    pending = stream_tail()->remaining;
    kind = command[4];
    /* An immediate physical result must not release another visual's wait
     * markers. The native consumer decrements this temporary count to one;
     * restore the actual count and clock after its presentation is queued. */
    if (isolated)
        stream_tail()->remaining = 2;
    command[4] &= 15;
    playback(actor)->results[1] = offset;
    playback(actor)->queued = playback(actor)->reload = 1;
    lc_complete_visual_impact(id, 10);
    command[4] = (u8)kind;
    playback(actor)->results[1] = head;
    playback(actor)->queued = queued;
    playback(actor)->reload = reload;
    if (isolated) {
        stream_tail()->remaining = pending;
        stream_tail()->cursor = cursor;
        stream->elapsed = clock;
        stream->time = total;
    }
}
static void lc_flush_after(int isolated) {
    int i, n;
    if (PLAY->afterStream != g_battle_command_stream)
        return;
    n = PLAY->afterCount;
    PLAY->afterCount = 0;
    for (i = 0; i < n; i++)
        lc_deliver_after(PLAY->after[i], isolated);
}
static void lc_apply_visual_impact(int id, int kind) {
    BattleRosterRecord *actor;
    int at, end, resultKind, amount, hp;
    unsigned short originalHP;
    u32 offset, scan, next, time;
    u8 *packet;
    if (id < 0 || id >= 20 || !PLAY->enabled || PLAY->stream != g_battle_command_stream) {
        lc_complete_visual_impact(id, kind);
        return;
    }
    actor = &g_battle_scene_context->roster[id];
    at = PLAY->next[id];
    if (!PLAY->count[id]) {
        lc_complete_visual_impact(id, kind);
        return;
    }
    if (at >= PLAY->count[id])
        return;
    end = at + 1;
    while (end < PLAY->count[id] && (PLAY->results[id][end] & CONTINUATION))
        ++end;
    /* Reserve continuation notifications before the first result, so the final
     * hit cannot release the battle's completion barrier prematurely. */
    (stream_tail()->remaining) += end - at - 1;
    originalHP = actor->hp;
    /* The original consumer expects reversed pending offsets and indexes by
     * byteD0. Present exactly one entry, so it never reads past actor+0xCC. */
    do {
        offset = PLAY->results[id][at] & 0x7fffffffU;
        packet = PLAY->stream->commands + offset;
        resultKind = packet[4] & 63;
        amount = (packet[5] << 8) | packet[6];
        playback(actor)->results[1] = offset;
        playback(actor)->queued = 1;
        playback(actor)->reload = 1;
        lc_complete_visual_impact(id, kind);
        if (playback(actor)->queued)
            break;
        PLAY->next[id] = ++at;
        if (at >= end)
            break;
        /* The native callback restores pre-impact HP while it queues visual
         * commands. A continuation must nevertheless calculate its reaction
         * from the preceding result: two individually nonlethal losses can
         * be lethal together. Restore the real playback state below. */
        hp = actor->hp;
        if (resultKind == 0 || resultKind == 1 || resultKind == 13) {
            hp -= amount;
            if (hp < 0)
                hp = 0;
        } else if (resultKind == 2) {
            hp += amount;
            if (hp > actor->max_hp)
                hp = actor->max_hp;
        }
        actor->hp = (unsigned short)hp;
        /* Petrification's native writer does not update ready-time, but emits
         * its state change after the hit and recovery poses. A secondary cure
         * must follow that generated command. */
        if (resultKind == 11) {
            scan = 0;
            time = 0;
            while (scan < stream_tail()->length) {
                packet = PLAY->stream->commands + scan;
                time += packet[2];
                if (packet[0] == 0x23 && packet[3] == id && time > actor->scheduled_time)
                    actor->scheduled_time = time;
                next = battle_command_next_offset(scan);
                if (next <= scan)
                    break;
                scan = next;
            }
        }
    } while (1);
    actor->hp = originalHP;
}
void lc_attack_visual_impact(int id, int kind) {
    int i, target;
    u32 share = 0;
    if (PLAY->enabled && PLAY->stream == g_battle_command_stream && id == PLAY->targets[0]) {
        share = PLAY->sharedImpactTargets;
        PLAY->sharedImpactTargets = 0;
    }
    lc_apply_visual_impact(id, kind);
    if (!share)
        return;
    /* Deliver selected victims outside the artwork's coverage at its anchor's
     * genuine impact, keeping the original reaction writer. */
    for (i = 1; i < STRIKE_LIMIT && PLAY->targets[i] != 255; i++) {
        target = PLAY->targets[i];
        if (target < 20 && (share & (1U << target)) && PLAY->next[target] < PLAY->count[target])
            lc_apply_visual_impact(target, 10);
    }
}
