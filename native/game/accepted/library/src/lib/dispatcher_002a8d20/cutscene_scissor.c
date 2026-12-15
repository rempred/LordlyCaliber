/*
 * Vertical clipping for cutscene command 0x3B when the resource ID is nonzero. D_8022A978
 * stores one DispatchScissor. Top and bottom are insets from opposite edges of the screen.
 *
 * For a reveal over 12 draws, use starts of -1, -1, targets of 0, 0 and duration 12. Both
 * insets first draw at 22. A nonzero hold keeps the final rectangle visible after the 0x3C
 * motion test clears.
 */

#include "game/combat_draw_commands.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

extern DispatchScissor *D_8022A978;
extern u8 D_8022A980;

void *resource_alloc(unsigned int size);
void *resource_free(void *);
int func_00283D94(int end, int start, int step, int duration);

/* === Scissor setup === */

/*
 * Start or replace the current interpolation and set dispatch status to 0x80. All six
 * arguments are stored as signed halfwords. Use a positive duration for motion.
 */
void cutscene_scissor_start(s32 start_top, s32 start_bottom, s32 top, s32 bottom, s32 duration, s32 hold)
{
    D_8022A980 = 0x80;
    if (D_8022A978 == 0) {
        D_8022A978 = resource_alloc(sizeof(*D_8022A978));
    }
    /* Only the pair of sentinels selects the default 24 pixel insets. */
    if (start_top == -1 && start_bottom == -1) {
        D_8022A978->start_top = 24;
        D_8022A978->start_bottom = 24;
    } else {
        D_8022A978->start_top = start_top;
        D_8022A978->start_bottom = start_bottom;
    }
    {
        DispatchScissor *state = D_8022A978;
        state->top = top;
        state->bottom = bottom;
        state->elapsed = 0;
        state->duration = duration;
        state->hold = hold;
    }
}

/* === Draw and completion === */

/* Pack a pixel coordinate into a 12 bit field in quarter pixel units. */
#define COORD(value) ((unsigned int)(int)((float)(value) * 4.0f) & 0xFFF)

/*
 * Return 1 when a scissor is emitted. The last interpolation draws its target, then the next
 * call either repeats it or frees the state and returns 0.
 */
int cutscene_scissor_update_and_emit(void)
{
    DispatchScissor *state = D_8022A978;
    int top, bottom;
    if (state == 0) {
        return 0;
    }
    /* A zero duration starts here, so an unheld request draws nothing. */
    if (state->elapsed == state->duration) {
        if (state->hold == 0) {
            resource_free(state);
            D_8022A978 = 0;
            return 0;
        }
        /* X spans 0 to 319. Clamp negative top to zero and encode lower Y of 240 as 239. */
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000 | (state->top < 0 ? 0 : COORD(state->top)),
                         0x004FC000 | (239 - D_8022A978->bottom == 240 ? 0x3BC : COORD(239 - D_8022A978->bottom)));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        return 1;
    } else {
        /*
         * Sample steps 1 through duration. Each inset is start plus the integer quotient of
         * (target minus start) times elapsed divided by duration.
         */
        state->elapsed++;
        top = func_00283D94(state->top, state->start_top, state->elapsed, state->duration);
        bottom = func_00283D94(D_8022A978->bottom, D_8022A978->start_bottom,
                              D_8022A978->elapsed, D_8022A978->duration);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000 | (top < 0 ? 0 : COORD(top)),
                         0x004FC000 | (239 - bottom == 240 ? 0x3BC : COORD(239 - bottom)));
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    return 1;
}

/* Report unfinished motion only. A held target still draws while this returns zero. */
s32 cutscene_scissor_is_moving(void)
{
    DispatchScissor *state = D_8022A978;
    return state && state->elapsed != state->duration;
}

/* Release the scissor explicitly, including a held rectangle. */
void func_002ADA48(void)
{
    resource_free(D_8022A978);
    D_8022A978 = 0;
}
