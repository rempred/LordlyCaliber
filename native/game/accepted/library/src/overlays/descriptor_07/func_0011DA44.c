#include "common/types.h"

extern u8 D_80214A60, D_801F365D;
extern s32 D_801F0DE0, D_801EACC4;
extern s32 D_801F0B10, D_801F0B14, D_801F0B18;
extern s32 D_801F36C4, D_801F36C8, D_801F36CC;
void func_0011D5EC(s32);
void func_0011D8D4(s32);

void func_0011DA44(s32 *state)
{
    s32 restore = 0;

    if (*state == 1) {
        if (D_80214A60 == 1) {
            func_0011D5EC(1);
            *state = 0;
        } else if (D_80214A60 == 2) {
            D_801F0DE0 = 1;
            D_801F365D &= ~1;
            *state = 0;
            restore = 1;
        }
    } else if (*state == 2) {
        if (D_80214A60 == 1) {
            func_0011D8D4(1);
            *state = 0;
        } else if (D_80214A60 == 2) {
            D_801F0DE0 = 1;
            D_801F365D &= ~1;
            *state = 0;
            restore = 1;
        }
    }

    if (restore && D_801EACC4) {
        D_801EACC4 = 0;
        D_801F36C4 = D_801F0B10;
        D_801F36C8 = D_801F0B14;
        D_801F36CC = D_801F0B18;
    }
}
