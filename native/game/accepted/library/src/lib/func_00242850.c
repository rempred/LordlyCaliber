#include "common/types.h"

extern s32 D_801F0400;
extern float D_801CE8EC, D_801CE8F0;
extern float D_801F0540, D_801F0544;
extern const double D_801F0520, D_801F0528;
void func_002071F4(void);
void func_001F0B40(void);
s32 func_002424A4(void);

s32 func_00242850(void)
{
    s32 result;
    s16 reached;

    func_002071F4();
    func_001F0B40();
    result = func_002424A4();
    if (D_801F0400) {
        reached = 0;
        if (D_801CE8EC != D_801F0540) {
            D_801CE8EC += (D_801F0540 + D_801F0520) / D_801F0528;
            if (D_801F0540 <= D_801CE8EC) {
                D_801CE8EC = D_801F0540;
                reached++;
            }
        }
        if (D_801CE8F0 != D_801F0544) {
            D_801CE8F0 += D_801F0544 / 10.0f;
            if (D_801F0544 <= D_801CE8F0) {
                D_801CE8F0 = D_801F0544;
                reached++;
            }
        }
        if (reached)
            D_801F0400 = 2;
    } else {
        D_801CE8F0 = 0.0f;
        D_801CE8EC = -90.0f;
    }
    return result;
}
