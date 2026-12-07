#include "game/camera_f63_view.h"

float func_0002d3e0(float, float);
extern const double D_80243C98;
extern const double D_80243CA0;
extern const double D_80243CA8;
extern float D_8022A984, D_8022A988, D_8022A98C;

void func_002B3300(CamF63 *camera)
{
    float x = camera->eye[0] - camera->at[0];
    float y = camera->eye[1] - camera->at[1];
    float z = camera->eye[2] - camera->at[2];
    float xy = __builtin_sqrtf(y * y + x * x);
    float zy = __builtin_sqrtf(z * z + y * y);
    float xz = __builtin_sqrtf(x * x + z * z);

    double scale;

    scale = D_80243C98;
    D_8022A984 = func_0002d3e0(xy, z) * scale / D_80243CA0 + D_80243CA8;
    D_8022A988 = func_0002d3e0(zy, x) * scale / D_80243CA0 + D_80243CA8;
    D_8022A98C = func_0002d3e0(xz, y) * scale / D_80243CA0 + D_80243CA8;
}
