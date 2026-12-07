#include "game/scene_projection.h"

typedef signed short s16;
typedef signed int s32;
typedef float f32;
extern s16 D_801D071C;
extern s16 D_801D0820;
extern f32 D_801D06F0;
extern f32 D_801D0718;
extern f32 D_801D0740;
extern f32 D_801D0764;
extern f32 D_801D0768;
extern f32 D_801D0814;
extern s32 D_801D0838;
extern s32 D_801D0734;
extern s32 D_801D070C;
extern s32 D_801CEAB0;
s32 func_00201B4C(s32 index);
s32 func_00201B6C(s32 index);
s32 func_00201B8C(s32 index);
extern float D_801CE8CC, D_801CE8D0, D_801CE8D4, D_801CE8D8, D_801CE8DC, D_801CE8E0;
extern float D_801CE8E4, D_801CE8E8, D_801CE8EC, D_801CE8F0, D_801CE8F4;
extern float D_801D0720, D_801D072C, D_801D0704, D_801D0730, D_801D083C, D_801D0700, D_801D06FC, D_801D0710;
extern int D_801CE8FC;
extern const double D_801CFDB0, D_801CFDB8;
extern float __builtin_sqrtf(float);
float __builtin_sqrtf(float);
float func_0002d3e0(float, float);
void func_001F1F20(void)
{
    float dx, dy, dz;
    s32 position;
    D_801CE8F4 = 0.0f;
    D_801D0720 = D_801CE8CC;
    D_801D072C = D_801CE8D0;
    D_801D0704 = D_801CE8D4;
    D_801D0730 = D_801CE8D8;
    D_801D083C = D_801CE8DC;
    D_801D0700 = D_801CE8E0;
    D_801D06FC = D_801CE8E4;
    D_801D0710 = D_801CE8E8;
    dx = D_801D0720 - D_801D0730;
    dy = D_801D072C - D_801D083C;
    dz = D_801D0704 - D_801D0700;
    D_801CE8EC = func_0002d3e0(__builtin_sqrtf(dy * dy + dx * dx), dz) * 180.0f / D_801CFDB0 + D_801CFDB8;
    D_801CE8F0 = func_0002d3e0(dx, dz) * 180.0f / D_801CFDB0;
    D_801D0838 = func_00201B4C(D_801CEAB0);
    D_801D0734 = func_00201B6C(D_801CEAB0);
    position = func_00201B8C(D_801CEAB0);
    D_801D0768 = D_801D06F0 = D_801D0838;
    D_801D0718 = D_801D0740 = D_801D0734;
    D_801D070C = position;
    D_801D0814 = D_801D0764 = position;
    D_801D071C = 0xFF;
    D_801D0820 = 0;
    D_801CE8FC = func_00201B38(D_801CEAB0);
}
