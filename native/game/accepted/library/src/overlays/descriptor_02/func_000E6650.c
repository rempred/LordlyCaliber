#include "game/ovl02_dialogue.h"
#include "common/syncprintf.h"

extern u8 D_800E7ABA, D_800E920C;
extern u16 *D_800C4BDC, *D_800C4C4C;
extern char D_8019E22C[];
#include "game/sound_loader_calls.h"
extern void func_000ea184(void), func_000ea628(void), func_000eacc0(void);

void func_000E6650(void)
{
    switch (DIALOGUE->field3C) {
    case 0:
        DIALOGUE->field3C++;
        break;
    case 1:
        func_000ea184();
        if (!(D_800E7A30.flags & 0x800)) {
            if (DIALOGUE->field41) func_000ea628();
            if (DIALOGUE->field3E && !DIALOGUE->field41) DIALOGUE->field3C = 2;
        }
        break;
    case 2:
        do {
            u8 previous = D_800E920C;
            if (func_000E87F8() != previous) break;
        } while (!DIALOGUE->field51 && (*D_800C4BDC & 0x8000));
        break;
    case 3:
        if (*D_800C4BDC & 0x8000) DIALOGUE->field3C = 2;
        else if ((D_800E7AC1 & 1) && (*D_800C4BDC & 0x4000)) func_000eacc0();
        break;
    case 4: {
        u8 *flags = &D_800E7ABA;
        if (*flags & 2) {
            *flags &= ~3;
            DIALOGUE->field3C = 2;
        }
        break;
    }
    case 5:
        func_000ea628();
        if (!DIALOGUE->field41) DIALOGUE->field3C = 2;
        break;
    case 6:
        DIALOGUE->field43 += 16;
        if (*D_800C4BDC & 0x8000) {
            DIALOGUE->field3C = 2;
            DIALOGUE->field42 = 0;
        } else if ((D_800E7AC1 & 1) && (*D_800C4BDC & 0x4000)) func_000eacc0();
        break;
    case 7:
        if (*D_800C4C4C & 0x800) {
            if (DIALOGUE->field44 >= 2) {
                DIALOGUE->field44--;
                func_0003ff4c(1, 4, 6, 30, 0);
            }
        } else if (*D_800C4C4C & 0x400) {
            if (DIALOGUE->field44 < DIALOGUE->field45) {
                DIALOGUE->field44++;
                func_0003ff4c(1, 4, 6, 30, 0);
            }
        } else if (*D_800C4BDC & 0x8000) {
            if (DIALOGUE->field44 >= 2) func_000ea684(DIALOGUE->field44 + '0');
            DIALOGUE->lineFlags[DIALOGUE->field53 + DIALOGUE->field44 + DIALOGUE->field46] = 1;
            DIALOGUE->field44 = 0;
            DIALOGUE->field3C = 2;
            func_0003ff4c(1, 4, 0, 50, 0);
        } else if ((D_800E7AC1 & 1) && (*D_800C4BDC & 0x4000)) func_000eacc0();
        break;
    case 8:
        if (!--DIALOGUE->delay || (!DIALOGUE->field51 && (*D_800C4BDC & 0x8000)))
            DIALOGUE->field3C = 2;
        break;
    case 9:
        if (DIALOGUE->portraitAlpha - 50 < 0) {
            DIALOGUE->portraitAlpha = 0;
            DIALOGUE->field3C++;
            DIALOGUE->portrait = DIALOGUE->field16;
        } else DIALOGUE->portraitAlpha -= 50;
        break;
    case 10:
        if (DIALOGUE->portraitAlpha + 50 >= 255) {
            DIALOGUE->portraitAlpha = 255;
            DIALOGUE->field3C = 2;
        } else DIALOGUE->portraitAlpha += 50;
        break;
    case 11:
        if ((*D_800C4BDC & 0x8000) || !--DIALOGUE->delay) DIALOGUE->field3C = 2;
        break;
    case 99: {
        DialogueState *state = DIALOGUE;
        state->field3E = 0;
        state->targetX = state->currentX;
        state->targetY = state->currentY;
        DIALOGUE->field3C++;
        break;
    }
    default:
        if (!DIALOGUE->field3E) func_000ea184();
        break;
    }
    if (D_800E7ABA & 16) func_000ea350();
    func_000ea28c();
    if (DIALOGUE->field34 > 0x300) {
        func_00023940(D_8019E22C, DIALOGUE->field34);
        for (;;) {}
    }
}
