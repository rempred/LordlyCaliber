#include "game/dispatch_edges.h"
#include "game/boot_memory_copy.h"

typedef float FloatMatrix[4][4];
typedef struct {
    u32 matrix[16];
    void *history[3];
    u8 fields4C[0x798 - 0x4C];
    FloatMatrix target, start;
    float scale_x, scale_y;
    u8 opacity[3], field823;
    s32 next, elapsed, duration, end;
    u8 fields834[6], steps, reversed, mode, alpha;
} MatrixTransition;

#define TRANSITION ((MatrixTransition *)g_cutscene_dispatch_state)

extern const double D_80243CC0;
extern void guScaleF(FloatMatrix matrix, float x, float y, float z);
extern void guMtxF2L(FloatMatrix matrix, void *output);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *block);

static inline void release_history_slot(u8 index)
{
    MatrixTransition *state;

    resource_free(TRANSITION->history[index]);
    state = TRANSITION;
    state->history[index] = 0;
    state->next = 0;
    state->mode = 4;
}

static inline void finish_cleanup(MatrixTransition *state)
{
    if (state->end <= state->elapsed) {
        u8 slot;

        state->duration = 0;
        for (slot = 0; slot < 3; slot++) {
            release_history_slot(slot);
        }
    }
}

static inline void advance_cleanup(MatrixTransition *state)
{
    s32 phase, elapsed;

    phase = state->elapsed;
    elapsed = ++state->elapsed;
    if (elapsed % 5 == 0 && TRANSITION->steps) {
        state->elapsed = phase + 2;
        if (TRANSITION->history[TRANSITION->next % 3]) {
            resource_free(state->history[state->next % 3]);
            TRANSITION->history[TRANSITION->next % 3] = 0;
        }
        TRANSITION->next++;
    }
    finish_cleanup(TRANSITION);
}

static inline void retain_history(MatrixTransition *state, s32 index)
{
    void **entry;
    void *destination;

    if (state->elapsed % 5 != 0 || !state->steps) {
        return;
    }
    entry = &state->history[(u8)index];
    if (*entry == 0) {
        destination = resource_alloc(sizeof(state->matrix));
        TRANSITION->history[(u8)index] = destination;
    }
    destination = TRANSITION->history[(u8)index];
    memcpy_aligned(destination, TRANSITION->matrix, sizeof(state->matrix));
    {
        s32 elapsed;
        MatrixTransition *transition = TRANSITION;

        if (transition->reversed == 0) {
            elapsed = transition->elapsed;
        } else {
            elapsed = transition->duration - transition->elapsed;
        }
        {
            MatrixTransition *current = TRANSITION;
            s32 alpha = current->alpha;

            current->opacity[(u8)index] = alpha + (255 - alpha) * elapsed / current->duration;
        }
    }
    TRANSITION->next++;
}

void func_002B38D0(void)
{
    FloatMatrix target, result, start;
    MatrixTransition *state = TRANSITION;
    s32 elapsed;
    float weight;
    u8 row, column;

    if (state == 0) {
        return;
    }
    elapsed = state->duration;
    if (!elapsed) {
        return;
    }
    if (elapsed == -1) {
        advance_cleanup(state);
        return;
    }
    state->elapsed++;
    if (state->elapsed == state->duration) {
        state->duration = -1;
        state->end = state->elapsed + state->steps * 5;
        if (state->reversed == 0) {
            guScaleF(result, D_80243CC0 / state->scale_x, D_80243CC0 / state->scale_y, 1.0f);
        } else {
            memcpy_aligned(result, state->target, 64);
        }
    } else {
        float duration = state->duration;
        weight = state->elapsed;
        if (!state->reversed) {
            weight = (duration - weight) / duration;
        } else {
            weight /= duration;
        }
        memcpy_aligned(target, TRANSITION->target, 64);
        memcpy_aligned(start, TRANSITION->start, 64);
        for (row = 0; row < 4; row++) {
            for (column = 0; column < 4; column++) {
                result[row][column] = (target[row][column] - start[row][column]) * weight;
                result[row][column] += start[row][column];
            }
        }
    }
    {
        MatrixTransition *current = TRANSITION;
        s32 slot;
        s32 cycle = current->next;
        u32 remainder = cycle % 3;

        slot = (s32)remainder;
        guMtxF2L(result, TRANSITION);
        retain_history(TRANSITION, slot);
    }
}
