#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_vertex.h"

extern float func_00020bf0(float radians);
extern float sinf(float radians);
extern const double D_801D7B70, D_801D7B78, D_801D7B80;

void func_00248134(s32 radiusX, s32 radiusY, s32 centerX, s32 centerY, s32 alpha)
{
    s16 x[4], y[4];
    s32 degrees;
    Loader244Vertex *first = D_80197178;
    for (degrees = 0; degrees <= 360; degrees += 2) {
        float angle = degrees * D_801D7B78 / D_801D7B80;
        float cosine = func_00020bf0(angle);
        float sine = sinf(angle);
        x[0] = (s16)radiusX * cosine;
        y[0] = (s16)radiusY * sine;
        x[1] = ((s16)radiusX * cosine) * D_801D7B70;
        y[1] = ((s16)radiusY * sine) * D_801D7B70;
        x[2] = (320.0f * cosine) * 2.0f;
        y[2] = (240.0f * sine) * 2.0f;
        set_vertex(D_80197178++, x[0] + centerX, y[0] + centerY, 0);
        set_vertex(D_80197178++, x[1] + centerX, y[1] + centerY, alpha);
        set_vertex(D_80197178++, x[2] + centerX, y[2] + centerY, alpha);
    }
    for (degrees = 0; degrees < 360; degrees += 2) {
        COMBAT_DRAW_PAIR(0x0100600C, (u32)first);
        COMBAT_DRAW_PAIR(0x06000208, 0x00080600);
        COMBAT_DRAW_PAIR(0x06020408, 0x00040A08);
        first += 3;
    }
}
