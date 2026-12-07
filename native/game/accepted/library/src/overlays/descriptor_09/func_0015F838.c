#include "game/ovl09_draw.h"
#include "common/types.h"

extern s32 D_801F0DE0[], D_801F0DE8[], D_801F36C4[];
extern u8 D_80213780, D_80213781, D_80214C87;
extern s8 D_80214C80;

s32 func_0015F838(void *buffer)
{
    u8 *markers = buffer;
    s32 i;
    s32 result;
    if ((D_801F0DE0[0] == 1) | (D_801F0DE0[0] == 8)) {
        u8 state = D_80213780;
        if (state != D_80214C87) {
            D_80214C87 = state;
            if (state && D_80213781 != 255) {
                for (i = 0; i < 3; i++) {
                    if (D_801F36C4[i] == -1) {
                        if (D_801F0DE0[0] == 1) markers[i] = 1; else markers[i] = 2;
                        break;
                    }
                }
            }
        }
    }
    for (i = 0; i < 3; i++) {
        if (D_801F36C4[i] != -1) break;
        if (D_801F0DE8[0] == 2) markers[i] = 0;
    }
    result = 1;
    if (D_801F36C4[0] == -1 && D_80214C80 == -1)
        result = D_801F0DE0[0] == 42;
    return result;
}
