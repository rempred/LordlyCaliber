#include "game/ovl02_dialogue.h"

extern u8 D_800E7ABC, D_800E7ABD;
#define CONTROL D_800E7AC1
#define BELOW_LEFT(x) (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        ((DIALOGUE->style == 0 && DIALOGUE->portraitSide == 0) ? \
            (DIALOGUE->portrait >= 0 ? (x) < 56 : (x) < 8) : (x) < 8) : (x) < 7) : ((x) < 0))
#define RIGHT_EDGE (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        (DIALOGUE->style == 0 ? \
            (DIALOGUE->portraitSide ? DIALOGUE->columns * 7 - 1 : \
                DIALOGUE->columns * 7 + (DIALOGUE->portrait >= 0 ? 47 : -1)) : \
            DIALOGUE->columns * 7 - 1) : DIALOGUE->columns * 7 - 2) : DIALOGUE->columns * 7 - 9)
#define LEFT_EDGE (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        (DIALOGUE->style == 0 ? (DIALOGUE->portraitSide ? 8 : (DIALOGUE->portrait >= 0 ? 56 : 8)) : 8) : 7) : 0)

void func_000ea350(void)
{
    u32 x = D_800E7ABD | (D_800E7ABC << 8);
    if (!DIALOGUE->pointerSide)
        DIALOGUE->pointerX = x - (DIALOGUE->targetX - (s16)DIALOGUE->width / 2 + 20);
    else
        DIALOGUE->pointerX = x - (DIALOGUE->targetX - (s16)DIALOGUE->width / 2 - 12);
    {
        s32 x = DIALOGUE->pointerX;
        if (BELOW_LEFT(x)) DIALOGUE->pointerX = LEFT_EDGE;
    }
    {
        s32 x = DIALOGUE->pointerX;
        if (RIGHT_EDGE < x) {
            DialogueState *state = DIALOGUE;
            state->pointerX = !(CONTROL & 4) ?
                (state->style < 2 ?
                    ((state->style == 0 && state->portraitSide == 0) ?
                        state->columns * 7 + (state->portrait >= 0 ? 47 : -1) :
                        state->columns * 7 - 1) : state->columns * 7 - 2) : state->columns * 7 - 9;
        }
    }
}
