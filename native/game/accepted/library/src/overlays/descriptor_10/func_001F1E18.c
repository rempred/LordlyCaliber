#include "game/battle_scene_steps.h"

extern float D_801D0720, D_801D0730, D_801D072C, D_801D083C, D_801D0704, D_801D0700;
extern float D_801CE8EC, D_801CE8F0;
extern float D_801CE8F4;
extern const double D_801CFDA0, D_801CFDA8;
extern float __builtin_sqrtf(float);
extern float func_0002d3e0(float, float);

void func_001F1E18(void)
{
    float dx = D_801D0720 - D_801D0730;
    float dy = D_801D072C - D_801D083C;
    float dz = D_801D0704 - D_801D0700;

    D_801CE8F4 = 0.0f;
    D_801CE8EC = func_0002d3e0(__builtin_sqrtf(dy * dy + dx * dx), dz) * 180.0f / D_801CFDA0 + D_801CFDA8;
    D_801CE8F0 = func_0002d3e0(dx, dz) * 180.0f / D_801CFDA0;
}
