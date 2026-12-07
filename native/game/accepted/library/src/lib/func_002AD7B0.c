#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"
#include "game/combat_draw_commands.h"


extern DispatchScissor *D_8022A978;
extern void *resource_free(void *);
extern int func_00283D94(int end, int start, int step, int duration);

#define COORD(value) ((unsigned int)(int)((float)(value) * 4.0f) & 0xFFF)

int func_002AD7B0(void)
{
    DispatchScissor *state = D_8022A978;
    int top, bottom;
    if (state == 0) {
        return 0;
    }
    if (state->elapsed == state->duration) {
        if (state->hold == 0) {
            resource_free(state);
            D_8022A978 = 0;
            return 0;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000 | (state->top < 0 ? 0 : COORD(state->top)),
                         0x004FC000 | (239 - D_8022A978->bottom == 240 ? 0x3BC : COORD(239 - D_8022A978->bottom)));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        return 1;
    } else {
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
