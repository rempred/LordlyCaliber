#include "game/loader_2447a0_vertex.h"

extern float func_00020bf0(float radians);
extern void func_0029D468(u16 *vertex, s16 x, s16 y, s32 alpha);
extern float sinf(float radians);
extern const double D_80243D10, D_80243D18, D_80243D20;

void func_002B5D8C(s32 radiusX, s32 radiusY, s32 centerX, s32 centerY, s32 alpha)
{
    s16 x[4], y[4];
    s32 degrees;
    Loader244Vertex *first = D_80197178;
    for (degrees = 0; degrees <= 360; degrees += 12) {
        float angle = degrees * D_80243D18 / D_80243D20;
        float cosine = func_00020bf0(angle);
        float sine = sinf(angle);
        x[0] = (s16)radiusX * cosine;
        y[0] = (s16)radiusY * sine;
        x[1] = ((s16)radiusX * cosine) * D_80243D10;
        y[1] = ((s16)radiusY * sine) * D_80243D10;
        x[2] = (320.0f * cosine) * 2.0f;
        y[2] = (240.0f * sine) * 2.0f;
        func_0029D468((u16 *)D_80197178++, x[0] + centerX, y[0] + centerY, 0);
        func_0029D468((u16 *)D_80197178++, x[1] + centerX, y[1] + centerY, alpha);
        func_0029D468((u16 *)D_80197178++, x[2] + centerX, y[2] + centerY, alpha);
    }
    for (degrees = 0; degrees < 360; degrees += 12) {
        COMBAT_DRAW_PAIR(0x0100600C, (u32)first);
        COMBAT_DRAW_PAIR(0x06000208, 0x00080600);
        COMBAT_DRAW_PAIR(0x06020408, 0x00040A08);
        first += 3;
    }
}
