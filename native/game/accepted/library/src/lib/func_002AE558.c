#include "game/camera_f63_view.h"

extern float __builtin_sqrtf(float value);
extern float func_0002d3e0(float x, float y);
extern float D_8022A984, D_8022A988, D_8022A98C;
extern const double D_80243BF0, D_80243BF8;

void func_002AE558(CamF63 *camera)
{
    float dz = camera->at[2] - camera->eye[2];
    float dx = camera->at[0] - camera->eye[0];
    float dy = camera->at[1] - camera->eye[1];
    float horizontal;

    D_8022A98C = 0.0f;
    horizontal = __builtin_sqrtf(dz * dz + dx * dx);
    D_8022A984 = D_80243BF8 - func_0002d3e0(horizontal, dy) * 180.0f / D_80243BF0;
    D_8022A988 = (float)(func_0002d3e0(dx, dz) * 180.0f / D_80243BF0) + -180.0f;
}
