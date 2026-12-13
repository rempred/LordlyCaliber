/* Adapted from accepted func_0026F578.c, SHA256 bf7a3de424a8e10256b4b859583613e8527f13d5fd4b19724a54887a034b1250. */
#include "game/effect_runtime_e03_internal.h"
int lc_strike_is_list(u8 *);

/* This dispatcher supplies a fourth ordinal argument; some retail creators
 * do not consume it. Keep that physical call interface explicit. */
typedef void *(*StrikeCreator)(s16, u32, u32, s32);

typedef struct StrikeParameters {
    s16 effect;
    u8 source, reserved;
    u8 *targets;
    StrikeCreator create;
} StrikeParameters;

typedef struct StrikeSlot {
    u32 flags;
    E03Task *task;
} StrikeSlot;

typedef struct StrikeDriver {
    StrikeParameters parameters;
    s32 ordinal, target_index, next_slot, pending;
    StrikeSlot slots[8];
} StrikeDriver;

extern void func_00023780(void *, s32);
extern void func_00262830(s16);
extern StrikeParameters p02_parameters_80220F68;

s32 lc_attack_visual_strikes(u16 message, StrikeDriver *state) {
    s32 result = 0;
    s32 i, count;
    u32 value;
    StrikeSlot *slot;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        func_00023780(state, sizeof(*state));
        state->parameters = p02_parameters_80220F68;
        state->pending = 1;
        func_00262830(0x1000);
        break;
    case 0x1000:
        if (lc_strike_is_list(state->parameters.targets)) {
            for (i = 0; i < 8; i++)
                if (state->slots[i].task) {
                    func_00262830(0x1001);
                    return 0;
                }
        }
        value = state->parameters.targets[state->target_index];
        if (value != 0xFF) {
            ++state->target_index;
            slot = &state->slots[state->next_slot];
            /* Retail tests once, then branches to an unconditional self-loop
             * for an occupied slot; keep that one-test control flow explicit. */
            if (slot->task != 0) {
                for (;;) {
                }
            }
            slot->task = state->parameters.create(
                state->parameters.effect, state->parameters.source, value,
                lc_strike_is_list(state->parameters.targets) ? state->ordinal++ % 6
                                                            : state->ordinal++);
            if (++state->next_slot >= 8)
                state->next_slot = 0;
            --state->pending;
        } else {
            state->pending = 0;
        }
        func_00262830(0x1001);
        /* fall through */
    case 0x1001:
        /* This real initialization order preserves the pinned setup. */
        i = 0;
        count = 0;
        for (; i < 8; ++i) {
            slot = &state->slots[i];
            if (slot->task) {
                ++count;
                if (!(slot->flags & 1)) {
                    if (!lc_strike_is_list(state->parameters.targets) &&
                        func_0026285C(slot->task, 0x1000)) {
                        slot->flags |= 1;
                        ++state->pending;
                        func_00262830(0x1000);
                    }
                }
                if (func_0026285C(slot->task, 0x1001)) {
                    func_0026285C(slot->task, 0x101);
                    func_00023780(slot, sizeof(*slot));
                    if (lc_strike_is_list(state->parameters.targets)) {
                        state->pending = 1;
                        func_00262830(0x1000);
                    }
                }
            }
        }
        if (!count && !state->pending && state->parameters.targets[state->target_index] == 0xFF)
            func_00262830(0x1002);
        break;
    case 0x1003: {
        /* This callback receives the task payload, while the state belongs to its owner. */
        const u32 offset = (u32)&((E03Task *)0)->payload_24;
        const E03Task *task = (E03Task *)((u8 *)state - offset);
        if (task->state_08 == 0x1002)
            result = 1;
        break;
    }
    case 0x1002:
        break;
    }
    return result;
}
