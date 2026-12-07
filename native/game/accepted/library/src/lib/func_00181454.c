#include "game/scenario_17f9c0.h"

extern const double D_8021E0D0, D_8021E0D8, D_8021E0E0;
extern const double D_8021E0E8, D_8021E0F0, D_8021E0F8;

s32 func_00181454(float value)
{
    double lower = D_8021E0D0;
    if (lower <= value) {
        lower = D_8021E0D8;
        if (value < lower) {
            return 1;
        }
    } else {
        lower = D_8021E0E0;
    }
    if (lower <= value) {
        lower = D_8021E0E8;
        if (value < lower) {
            return 2;
        }
    } else {
        lower = D_8021E0F0;
    }
    if (lower <= value && value < D_8021E0F8) {
        return 3;
    }
    return 0;
}
