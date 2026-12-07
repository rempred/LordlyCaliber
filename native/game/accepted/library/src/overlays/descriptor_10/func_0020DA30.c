#include "common/types.h"

extern const double D_801D05B0, D_801D05B8, D_801D05C0;
extern const double D_801D05C8, D_801D05D0, D_801D05D8;
extern const u8 D_801CFC98[], D_801CFCA4[], D_801CFCB0[];

int func_0020DA30(int position, float angle)
{
    u8 index = position;
    double boundary = D_801D05B0;
    if (angle >= boundary) {
        boundary = D_801D05B8;
        if (angle < boundary) return D_801CFC98[index];
    } else {
        boundary = D_801D05C0;
    }
    if (angle >= boundary) {
        boundary = D_801D05C8;
        if (angle < boundary) return D_801CFCA4[index];
    } else {
        boundary = D_801D05D0;
    }
    if (angle >= boundary && angle < D_801D05D8) return D_801CFCB0[index];
    return index;
}
