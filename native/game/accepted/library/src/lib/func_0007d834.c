#include "game/cold_boot_loader_79730.h"

extern int __builtin_abs(int);

void func_0007d834(s32 x, s32 y)
{
    Loader79730State *state = D_80197AF8;
    s32 dx = x - state->referenceX;
    s32 dy = y - state->referenceY;
    s32 width = __builtin_abs(dx);
    s32 height = __builtin_abs(dy);

    if ((dx == 0) & (dy != 0)) {
        state->direction = dy > 0 ? 0 : 4;
    } else if ((dy == 0) & (dx != 0)) {
        state->direction = dx > 0 ? 2 : 6;
    } else if (dy > 0) {
        if (width < height / 2) {
            state->direction = 0;
        } else {
            state->direction = dx > 0 ? 1 : 7;
        }
    } else if (dy < 0) {
        if (width < height / 2) {
            state->direction = 4;
        } else {
            state->direction = dx > 0 ? 3 : 5;
        }
    }
}
