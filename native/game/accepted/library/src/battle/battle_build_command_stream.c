#include "game/battle_resolution_record.h"
#include "game/battle_scene.h"

extern u8 D_801939CC;
extern void battle_load_lookup_tables(void);
extern void battle_free_lookup_tables(void);
extern void func_00023780(void *, u32);
extern void *battle_roster_lookup_actor(unsigned int index);
struct Opt1F;
extern struct Opt1F *func_001F21A4(int);
extern int func_0020BF7C(void);
/* The getter produces a full zero-extended word, as declared by its existing callers. */
extern int func_0020BF8C(void);
extern int func_0020F8DC(void);
extern int func_0020F80C(void);
extern int battle_count_legion_support_soldiers(int);
extern int battle_choose_legion_support_first_side(void);
extern int func_00232458(u8 *, int *);
extern int battle_schedule_legion_support_attack(int *, int);
extern int battle_actor_resolve_turn(void *, int *);
extern void func_0021D1CC(int, int);

/*
 * An inline parameter keeps these two output addresses as direct call arguments.
 * A separate early address invariant changes LOOP hoisting and the saved frame.
 */
static inline void resolve_side(int *outTime, int side)
{
    battle_schedule_legion_support_attack(outTime, side);
}

void battle_build_command_stream(void)
{
    struct {
        BattleResolutionRecord records[6];
        int outTime;
    } work;
    BattleResolutionRecord selected;
    BattleRosterRecord *actor;
    BattleCommandStream *initialContext;
    BattleCommandStream *finalContext;
    BattleCommandStream *clearContext;
    BattleSceneContext *global;
    u8 *descriptor;
    int i;
    int maximum;
    int stopped;
    int oldRetry;
    int empty;
    int retries;
    u16 descriptorIndex;
    u32 globalTime;
    u32 finalTime;
    /* Sharing the count/time scalar preserves its saved register across these phases. */
    int savedValue;

    battle_load_lookup_tables();
    g_battle_command_stream->group = 0;
    g_battle_command_stream->field_822 = 0;
    initialContext = g_battle_command_stream;
    initialContext->wait = 0;
    initialContext->wait_limit = 0;
    global = g_battle_scene_context;
    initialContext->length = 0;
    *(u32 *)&initialContext->field_825[3] = 0;
    initialContext->word_00 = 0;
    global->field_6088 = 0;
    clearContext = g_battle_command_stream;
    global->result_flags = 0;
    func_00023780(clearContext->commands, sizeof(clearContext->commands));
    for (i = 0; i < 20; ++i) {
        actor = battle_roster_lookup_actor(i);
        if (actor != 0)
            actor->scheduled_time = 0;
    }

    descriptorIndex = *(u16 *)g_battle_scene_context->field_6076;
    work.outTime = 0;
    if (descriptorIndex != 0) {
        descriptor = (u8 *)func_001F21A4(descriptorIndex & 0xFF);
        /* The original has no local bit-index guard; its byte domain is upstream. */
        D_801939CC &= ~(1u << descriptor[0]);
        func_00232458(descriptor, &work.outTime);
        *(u16 *)g_battle_scene_context->field_6076 = 0;
    }

    for (;;) {
        if (g_battle_scene_context->forced_result_mode != 0 || func_0020F8DC() != 0)
            break;
        battle_build_row_action_order(work.records);
        battle_prioritize_side_one_row(work.records);
        stopped = 0;
        retries = 3;
        do {
            if (work.records[0].actors[0] != 0) {
                empty = work.records[0].actors[0] == 0;
                goto record_ready;
            }
            g_battle_command_stream->word_00++;
            {
                int firstQuantity;
                int secondQuantity;
                int side;
                int complete;
                if (func_0020BF8C() == 0) {
                    if (func_0020BF7C() == 0) {
                        firstQuantity = battle_count_legion_support_soldiers(0);
                        secondQuantity = battle_count_legion_support_soldiers(1);
                        savedValue = (firstQuantity != 0) + (secondQuantity != 0);
                    } else {
                        savedValue = 0;
                    }
                } else {
                    savedValue = 0;
                }
                if (savedValue == 0) {
                    complete = 0;
                    goto missing_head_checked;
                }
                side = battle_choose_legion_support_first_side();
                resolve_side(&work.outTime, side);
                if (func_0020F8DC() != 0) {
                    complete = 1;
                    goto missing_head_checked;
                }
                if (savedValue == 2) {
                    resolve_side(&work.outTime, side == 0);
                    if (func_0020F8DC() != 0) {
                        complete = 1;
                        goto missing_head_checked;
                    }
                }
                complete = 0;
missing_head_checked:
                if (complete) {
                    stopped = 1;
                    break;
                }
            }
            battle_build_row_action_order(work.records);
            /* Test before decrement: the missing-head path may run four times. */
            oldRetry = retries;
            --retries;
        } while (oldRetry);
        empty = work.records[0].actors[0] == 0;
record_ready:
        if (empty | stopped)
            break;
        selected = work.records[0];
        if (func_00230A9C(&selected, &work.outTime) != 0 ||
            func_0022F580(&selected, &work.outTime) != 0) {
            if (func_0020F8DC() != 0)
                break;
            continue;
        }
        if (selected.actors[0] == 0)
            continue;
        battle_actor_resolve_turn(selected.actors[0], &work.outTime);
        if (func_0020F8DC() != 0)
            break;
        if (selected.actors[1] == 0)
            continue;
        battle_actor_resolve_turn(selected.actors[1], &work.outTime);
        if (func_0020F8DC() != 0)
            break;
        if (selected.actors[2] == 0)
            continue;
        battle_actor_resolve_turn(selected.actors[2], &work.outTime);
        if (func_0020F8DC() != 0)
            break;
    }

    maximum = 0;
    for (i = 0; i < 20; ++i) {
        actor = battle_roster_lookup_actor(i);
        if (actor != 0 && maximum < actor->scheduled_time)
            maximum = actor->scheduled_time;
        finalTime = maximum;
    }
    globalTime = *(u32 *)&g_battle_command_stream->field_825[3];
    if (globalTime >= finalTime)
        finalTime = globalTime;
    savedValue = finalTime;
    g_battle_scene_context->field_6086 = 0;
    if ((func_0020BF7C() != 0 || func_0020BF8C() != 0) &&
        (func_0020F80C() != 0 || g_battle_scene_context->forced_result_mode != 0))
        g_battle_scene_context->field_6086 = 1;
    func_0021D1CC(0x41, (u32)savedValue + 20);
    battle_free_lookup_tables();
    finalContext = g_battle_command_stream;
    finalContext->group = 0;
    finalContext->cursor = 0;
    finalContext->elapsed = 0;
    finalContext->time = 0;
    g_battle_command_stream->field_822 = 0;
    g_battle_command_stream->word_00 = 0;
}
