#include "game/stage_map_site.h"
#include "common/types.h"
extern u8 D_8018F481;
extern s32 D_801F1070;
extern float *D_801F0D28;
extern const double D_801EE8C0;

s32 func_00130C2C(void)
{
    float point[3];
    float *unit;
    s32 i;
    u8 stage = D_8018F481;
    if (stage == 0x27 || (stage >= 0x2F && stage <= 0x30)
        || (stage >= 0x3C && stage <= 0x3D))
        return 0;
    if (stage == 0x33)
        return 0;
    if (stage == 8)
        return 6;
    unit = D_801F0D28;
    for (i = 0; i < D_801F1070; ++i) {
        float dx, dz;
        func_0012EA80(i, point);
        dx = unit[2] - point[0];
        if ((dx > 0.0f ? dx : -dx) < D_801EE8C0) {
            dz = unit[4] - point[2];
            if ((dz > 0.0f ? dz : -dz) < D_801EE8C0)
                break;
        }
    }
    if (i != D_801F1070)
        return i;
    return -1;
}
