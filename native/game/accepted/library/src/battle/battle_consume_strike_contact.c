#include "common/syncprintf.h"
#include "game/battle_callbacks.h"

enum {
    CMD_GROUP_WAIT_ENTRY = 0x1E,
    CMD_GROUP_WAIT_END = 0x20,
    ACTOR_INDEX_BROADCAST = 0xFF,
    STREAM_MODE_BROADCAST = 0x79,
    BATTLE_FLAG_STRIKE_APPLIED = 0x2000
};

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
    u32 command_offsets[9];
    u8 queued_count;
    u8 reload_pending;
} BattleImpactActor;

typedef struct BattleCommandStream {
    u32 word00;
    u32 elapsed;
    u32 time;
    u32 word0C;
    u8 commands[0x800];
    u32 cursor;
    u32 length;
    u8 wait;
    u8 wait_limit;
    u8 gap81A[6];
    u8 mode;
    u8 byte821;
    u8 byte822;
    u8 group;
    u8 remaining;
} BattleCommandStream;

/* Matches the parameter struct layout used by func_0022390C/3978/39D8/472C. */
typedef struct {
    u8 unk00[0x40];
    s32 flags;
    u8 unk44[0x50];
    s32 w94;
} Msg21;

extern BattleCommandStream *g_battle_command_stream;
extern const char D_801E6F00[];
extern void *battle_roster_lookup_actor(u32 index);
extern void func_0021CB30(u32 time);
extern u32 func_0021C970(u32 offset);
extern void battle_actor_write_back_record(void *actor);
extern void func_002242E4(u8 *actor, int argument, int time, int amount, int param_a8, u8 param_aa);
extern void func_0022431C(u8 *actor, int argument, int time, int amount, int param_a8);
extern void func_00223874(u8 *actor, int argument, int time, int amount, u8 param_aa);
extern void func_0022390C(Msg21 *actor, int argument, int time, int param_a8);
extern void func_00223978(Msg21 *actor, int argument, int time);
extern void func_00223A38(u8 *actor, int argument, int time, u8 amount_high);
extern void func_002239D8(Msg21 *actor, int argument, int time);
extern void func_00223514(u8 *actor, int argument, int time, int amount_low);
extern void func_0022434C(u8 *actor, int argument, int time, int amount, int param_a8, int param_aa);
extern void func_002244A8(u8 *actor, int argument, int time, int amount_low, int param_aa);
extern void func_0022472C(Msg21 *actor, int argument, int time, int param_aa, int amount);

static inline void clear_command_wait(u32 command_offset, int preserve_current)
{
    if (preserve_current && command_offset == g_battle_command_stream->cursor) {
        g_battle_command_stream->commands[command_offset + 2] = g_battle_command_stream->elapsed;
    } else {
        g_battle_command_stream->commands[command_offset + 2] = 0;
    }
}

static inline void update_group_waits(int preserve_current)
{
    u32 scan_offset;
    u32 entry_offset;

    if (g_battle_command_stream->remaining != 0) {
        return;
    }

    for (scan_offset = 0; scan_offset < g_battle_command_stream->length; scan_offset = func_0021C970(scan_offset)) {
        if (g_battle_command_stream->commands[scan_offset] == CMD_GROUP_WAIT_ENTRY) {
            entry_offset = scan_offset;
            while (g_battle_command_stream->commands[scan_offset] == CMD_GROUP_WAIT_ENTRY) {
                scan_offset = func_0021C970(scan_offset);
            }
            if (g_battle_command_stream->commands[scan_offset] == CMD_GROUP_WAIT_END &&
                g_battle_command_stream->commands[scan_offset + 3] == g_battle_command_stream->group) {
                while (g_battle_command_stream->commands[entry_offset] == CMD_GROUP_WAIT_ENTRY) {
                    clear_command_wait(entry_offset, preserve_current);
                    entry_offset = func_0021C970(entry_offset);
                }
                clear_command_wait(entry_offset, preserve_current);
                break;
            }
        }
    }
}

void battle_consume_strike_contact(s16 actor_index, s32 argument)
{
    BattleImpactActor *actor;
    BattleImpactStats saved_stats;
    u8 *command;
    int amount;

    if (g_battle_command_stream == 0) {
        return;
    }

    if (actor_index == ACTOR_INDEX_BROADCAST && g_battle_command_stream->mode == STREAM_MODE_BROADCAST) {
        func_0021CB30(g_battle_command_stream->time);
        update_group_waits(1);
        return;
    }

    actor = battle_roster_lookup_actor(actor_index);
    if (actor == 0) {
        int stopped = 0;
        int resume = 1;
        func_80093540(D_801E6F00);
        while (stopped != resume) {
        }
    }

    if (actor->queued_count == 0) {
        return;
    }

    saved_stats = actor->stats;
    g_battle_command_stream->wait = g_battle_command_stream->wait_limit;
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

    amount = (actor->amount_high << 8) + actor->amount_low;
    switch (actor->result_kind) {
    case 0:
        func_002242E4((u8 *)actor, argument, g_battle_command_stream->time, amount, actor->param_a8, actor->param_aa);
        break;
    case 1:
        func_0022431C((u8 *)actor, argument, g_battle_command_stream->time, amount, actor->param_a8);
        break;
    case 2:
        func_00223874((u8 *)actor, argument, g_battle_command_stream->time, amount, actor->param_aa);
        break;
    case 3:
        func_0022390C((Msg21 *)actor, argument, g_battle_command_stream->time, actor->param_a8);
        break;
    case 4:
        func_00223978((Msg21 *)actor, argument, g_battle_command_stream->time);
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

    func_0021CB30(g_battle_command_stream->time);
    actor->stats = saved_stats;
    battle_actor_write_back_record(actor);
    actor->queued_count--;
    g_battle_command_stream->remaining--;
    update_group_waits(0);
}
