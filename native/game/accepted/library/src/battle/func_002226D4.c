#include "game/battle_callbacks.h"
#include "common/syncprintf.h"

typedef struct {
    u32 words[8];
    u32 flags;
    u32 word44;
} ImpactStats;

typedef struct {
    u8 prefix[0x20];
    ImpactStats stats;
    u8 gap48[0x5D];
    u8 result, high, low, byteA8, byteA9, byteAA, byteAB;
    u32 offsets[9];
    u8 queued, reload;
} ImpactActor;

typedef struct {
    u32 word00, elapsed, time, word0C;
    u8 commands[0x800];
    u32 cursor, length;
    u8 wait, wait_limit, gap81A[6], mode, byte821, byte822, group, remaining;
} ImpactStream;

typedef struct {
    u8 unk00[0x40];
    s32 flags;
    u8 unk44[0x50];
    s32 w94;
} Msg21;

extern ImpactStream *D_801CE8C0;
extern const char D_801E6F00[];
extern void *battle_roster_lookup_actor(u32 index);
extern void func_0021CB30(u32 time);
extern u32 func_0021C970(u32 offset);
extern void func_0021C140(void *actor);
extern void func_002242E4(u8 *, int, int, int, int, u8);
extern void func_0022431C(u8 *, int, int, int, int);
extern void func_00223874(u8 *, int, int, int, u8);
extern void func_0022390C(Msg21 *, int, int, int);
extern void func_00223978(Msg21 *, int, int);
extern void func_00223A38(u8 *, int, int, u8);
extern void func_002239D8(Msg21 *, int, int);
extern void func_00223514(u8 *, int, int, int);
extern void func_0022434C(u8 *, int, int, int, int, int);
extern void func_002244A8(u8 *, int, int, int, int);
extern void func_0022472C(Msg21 *, int, int, int, int);

static inline void update_group_waits(int preserve_current)
{
    u32 scan, first;

    if (D_801CE8C0->remaining != 0)
        return;
    for (scan = 0; scan < D_801CE8C0->length; scan = func_0021C970(scan)) {
        if (D_801CE8C0->commands[scan] == 0x1E) {
            first = scan;
            while (D_801CE8C0->commands[scan] == 0x1E)
                scan = func_0021C970(scan);
            if (D_801CE8C0->commands[scan] == 0x20 &&
                D_801CE8C0->commands[scan + 3] == D_801CE8C0->group) {
                while (D_801CE8C0->commands[first] == 0x1E) {
                    if (preserve_current && first == D_801CE8C0->cursor)
                        D_801CE8C0->commands[first + 2] = D_801CE8C0->elapsed;
                    else
                        D_801CE8C0->commands[first + 2] = 0;
                    first = func_0021C970(first);
                }
                if (preserve_current && first == D_801CE8C0->cursor)
                    D_801CE8C0->commands[first + 2] = D_801CE8C0->elapsed;
                else
                    D_801CE8C0->commands[first + 2] = 0;
                break;
            }
        }
    }
}

void func_002226D4(s16 actor_index, s32 argument)
{
    ImpactActor *actor;
    ImpactStats saved;
    u8 *command;
    int amount;

    if (D_801CE8C0 == 0)
        return;
    if (actor_index == 0xFF && D_801CE8C0->mode == 0x79) {
        func_0021CB30(D_801CE8C0->time);
        update_group_waits(1);
        return;
    }
    actor = battle_roster_lookup_actor(actor_index);
    if (actor == 0) {
        int stopped = 0, resume = 1;
        func_80093540(D_801E6F00);
        while (stopped != resume) {}
    }
    if (actor->queued == 0)
        return;

    saved = actor->stats;
    D_801CE8C0->wait = D_801CE8C0->wait_limit;
    if (actor->reload) {
        command = &D_801CE8C0->commands[*(u32 *)((u32)actor + ((u32)actor->queued << 2) + 0xAC)];
        actor->result = command[4];
        actor->high = command[5];
        actor->low = command[6];
        actor->byteA8 = command[7];
        actor->byteA9 = command[8];
        actor->byteAA = command[9];
    }
    amount = (actor->high << 8) + actor->low;
    switch (actor->result) {
    case 0:
        func_002242E4((u8 *)actor, argument, D_801CE8C0->time, amount, actor->byteA8, actor->byteAA);
        break;
    case 1:
        func_0022431C((u8 *)actor, argument, D_801CE8C0->time, amount, actor->byteA8);
        break;
    case 2:
        func_00223874((u8 *)actor, argument, D_801CE8C0->time, amount, actor->byteAA);
        break;
    case 3:
        func_0022390C((Msg21 *)actor, argument, D_801CE8C0->time, actor->byteA8);
        break;
    case 4:
        func_00223978((Msg21 *)actor, argument, D_801CE8C0->time);
        break;
    case 6:
        func_00223A38((u8 *)actor, argument, D_801CE8C0->time, actor->high);
        break;
    case 7:
        func_002239D8((Msg21 *)actor, argument, D_801CE8C0->time);
        break;
    case 11:
        func_00223514((u8 *)actor, argument, D_801CE8C0->time, actor->low);
        break;
    case 13:
        func_0022434C((u8 *)actor, argument, D_801CE8C0->time, amount, actor->byteA8, actor->byteAA);
        saved.flags |= 0x2000;
        break;
    case 14:
        func_002244A8((u8 *)actor, argument, D_801CE8C0->time, actor->low, actor->byteAA);
        saved.flags |= 0x2000;
        break;
    case 15:
        func_0022472C((Msg21 *)actor, argument, D_801CE8C0->time, actor->byteAA, amount);
        break;
    }
    func_0021CB30(D_801CE8C0->time);
    actor->stats = saved;
    func_0021C140(actor);
    actor->queued--;
    D_801CE8C0->remaining--;
    update_group_waits(0);
}
