#include "game/loader_2447a0_pose.h"

extern u32 func_002050AC(u32 handle, u32 sequence, u32 step, u8 *, u8 *, u8 *);
extern void func_00208DC8(void *channel, int value);
extern void *func_0002CD70(void *destination, int value, unsigned size);
extern u8 g_func_0015DF10_match[], g_func_0015DF10_default[];
extern u16 D_801CF3F0[];

static inline void update_pose(Loader244Pose *state)
{
    u8 byte0, byte1, byte2;
    u32 code, i;
    int sum;
    u8 *cursor;
    if (state->delay <= 0) {
        do {
            u16 next = (u16)state->step + 1;
            state->step = next;
            code = func_002050AC(state->handle, state->sequence, (s16)next, &byte0, &byte1, &byte2);
            switch (code & 0xFF) {
            case 1: {
                int first = byte0;
                int second = byte1;
                state->frame = first;
                state->delay = second;
                break;
            }
            case 21: {
                int first = byte0 + (byte1 << 8);
                int second = byte2;
                state->frame = first;
                state->delay = second;
                break;
            }
            case 3:
                state->delay = byte0;
                break;
            case 0:
                if (state->depth) {
                    --state->depth;
                    state->sequence = state->savedSequence[state->depth];
                    state->step = state->savedStep[state->depth];
                } else {
                    state->sequence = 0;
                    state->step = -1;
                }
                break;
            case 17:
            case 18:
                func_00208DC8(g_func_0015DF10_match, D_801CF3F0[(byte0 << 8) + byte1]);
                break;
            case 19:
            case 20:
                func_00208DC8(g_func_0015DF10_default, D_801CF3F0[(byte0 << 8) + byte1]);
                break;
            case 2: {
                u8 first = byte0;
                u8 second = byte1;
                state->x -= (s8)first;
                state->y -= (s8)second;
                break;
            }
            case 12: {
                u8 first = byte0;
                u8 second = byte1;
                u8 third = byte2;
                state->x += (s8)first;
                state->y += (s8)second;
                state->z += (s8)third;
                break;
            }
            case 13:
                if (byte0 == 255) func_0002CD70(state->levels, byte1, 16);
                else state->levels[byte0] = byte1;
                break;
            case 16:
                if (byte0 == 255) func_0002CD70(state->increments, byte1, 16);
                else state->increments[byte0] = byte1;
                break;
            case 15: {
                int first;
                state->savedSequence[state->depth] = state->sequence;
                state->savedStep[state->depth] = state->step;
                ++state->depth;
                first = byte0;
                state->step = -1;
                state->sequence = first;
                break;
            }
            case 5: {
                int first = byte0;
                state->step = -1;
                state->sequence = first;
                break;
            }
            case 14:
                if (state->loops && state->loopSequence[state->loops - 1] == state->sequence &&
                    state->loopStep[state->loops - 1] == state->step) {
                    if (--state->remaining[state->loops - 1] == 0) {
                        --state->loops;
                        break;
                    }
                } else {
                    if (!byte1) break;
                    state->loopSequence[state->loops] = state->sequence;
                    state->loopStep[state->loops] = state->step;
                    state->remaining[state->loops] = byte1;
                    ++state->loops;
                }
            case 4:
                state->step = byte0 - 1;
                break;
            }
        } while (state->delay <= 0);
    }
    i = 0;
    do {
        cursor = (u8 *)state + i;
        sum = cursor[0x16] + (s8)cursor[0x26];
        if (sum < 0) cursor[0x16] = 0;
        else if (sum >= 256) cursor[0x16] = 255;
        else cursor[0x16] = sum;
        ++i;
    } while (i < 16);
    state->delay -= 2;
}

void func_00244E70(Loader244Pose *state)
{
    update_pose(state);
}
