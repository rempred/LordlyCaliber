#include "game/ovl14_names.h"

extern s32 D_80230590, D_8023059C, D_802305A4;
extern u16 D_80230594;
extern s32 D_802305A8[4];
extern u8 D_802305CD;

void func_001C3534(void)
{
    D_802305A4 = 0;
    memset_00023780(D_802305A8, sizeof(D_802305A8));
    D_80230594 = 0;
    D_8023059C = 0;
    D_80230590 = -1;
    D_802305CD = 0;
}
