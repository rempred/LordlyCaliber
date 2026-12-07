#include "game/ovl02_dialogue.h"

void func_000ea28c(void)
{
    u16 *right_edge = &D_800E7A30.right;
    u16 old_right = *right_edge;
    DialogueState *state = D_8019E190.current;
    u16 width = old_right - D_800E7A30.left + 1 + state->expansion * 2;
    u16 height = D_800E7A30.bottom - D_800E7A30.top + 1 + state->expansion * 2;
    u16 left = state->start.xy.x - ((u32)width >> 1);
    u16 top;

    D_800E7A30.left = left;
    top = state->start.xy.y - ((u32)height >> 1);
    *right_edge = left + width - 1;
    D_800E7A30.top = top;
    D_800E7A30.bottom = top + height - 1;
    /* The conditional style read survives even though both paths choose full opacity. */
    if (!(D_800E7AC1 & 4)) {
        switch (state->style) {
        case 0:
        case 1:
            break;
        default:
            DIALOGUE->alpha = 255;
            return;
        }
    }
    DIALOGUE->alpha = 255;
}
