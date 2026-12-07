#include "game/scene_projection.h"

void func_00020d40(float matrix[4][4], float, float, float, float, float, float, float, float, float);
void guMtxCatF(float first[4][4], float second[4][4], float output[4][4]);
float sinf(float);
float func_00020bf0(float);
extern const double D_801D0650, D_801D0658, D_801D0660, D_801D0668, D_801D0670;

void func_00210200(float *output, float *point, float matrix[4][4],
                   float *target, float *eye, float *up, float angle)
{
    float view[4][4];
    float position[3];
    float projection_scale, depth;

    func_00020d40(view, eye[0], eye[1], eye[2], target[0], target[1], target[2],
                  up[0], up[1], up[2]);
    guMtxCatF(matrix, view, view);
    {
        float x = point[0], y = point[1], z = point[2];
        position[0] = x * view[0][0] + y * view[1][0] + z * view[2][0] + view[3][0];
        position[1] = x * view[0][1] + y * view[1][1] + z * view[2][1] + view[3][1];
        position[2] = x * view[0][2] + y * view[1][2] + z * view[2][2] + view[3][2];
    }
    /* The half-angle and its projected depth share a temporary in retail. */
    projection_scale = angle * D_801D0650 / D_801D0658;
    depth = position[2] * sinf(projection_scale);
    projection_scale = depth / func_00020bf0(projection_scale);
    output[0] = (D_801D0668 - position[0] * 320.0f / (projection_scale * D_801D0660)) / D_801D0670;
    output[1] = (240.0f - position[1] * 240.0f / projection_scale) / 2.0f;
}
