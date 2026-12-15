/*
 * Reset the campaign menu selection and tutorial state at startup.
 * func_00049574 sets the mode and clears the map or army script position
 * unless the corresponding resume flag is set.
 */
#include "common/types.h"

extern u8 D_801936B0[];
extern u8 D_80196AEC;
extern u8 D_801936E0;
extern u8 D_801951A0;
extern u8 D_80197AFC;
extern u8 D_80197AE6;
extern s32 D_801971E8;
extern u8 D_801969B4;
extern s32 D_80193674;

void bzero(void *destination, s32 size);

void func_00049510(void) {
    D_80196AEC = 0;
    D_801936E0 = 0;
    D_801951A0 = 0;
    D_80197AFC = 0;
    D_80197AE6 = 0;
    D_801971E8 = 0;
    D_801969B4 = 0;
    D_80193674 = 0;
    bzero(&D_801936B0[2], 5);
}

void func_00049574(u8 mode) {
    D_801936E0 = mode;
    if (mode == 1) {
        if ((D_80196AEC & 2) == 0) {
            D_801971E8 = 0;
        }
    } else if (mode == 2) {
        if ((D_80196AEC & 4) == 0) {
            D_80193674 = 0;
        }
    }
}
