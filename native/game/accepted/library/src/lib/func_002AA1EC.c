#include "game/resource_dispatcher.h"
#include "game/camera_f63_view.h"
extern float D_801CE8EC, D_801CE8F0, D_801CE8F4;
extern const double D_8023EC30, D_8023EC38, D_8023EC40, D_8023EC48;
extern float func_0002d3e0(float, float);
extern float __builtin_sqrtf(float);

void func_002AA1EC(void *record)
{
    CamF63 *camera = record;
    float eye_minus_at_y, dx, dz;
    float at_minus_eye_y;
    float eye_z = camera->eye[2];

    D_801CE8F4 = 0.0f;
    if (eye_z < 0.0f) {
        at_minus_eye_y = camera->at[1] - camera->eye[1];
        dx = camera->at[0] - camera->eye[0];
        dz = camera->at[2] - eye_z;
        D_801CE8EC = func_0002d3e0(
            __builtin_sqrtf(at_minus_eye_y * at_minus_eye_y + dx * dx), dz) * 180.0f / D_8023EC30 + D_8023EC38;
        D_801CE8F0 = (float)(func_0002d3e0(dx, dz) * 180.0f / D_8023EC30) - 180.0f;
    } else {
        D_801CE8F4 = 0.0f;
        eye_minus_at_y = camera->eye[1] - camera->at[1];
        dx = camera->eye[0] - camera->at[0];
        dz = eye_z - camera->at[2];
        D_801CE8EC = func_0002d3e0(
            __builtin_sqrtf(eye_minus_at_y * eye_minus_at_y + dx * dx), dz) * 180.0f / D_8023EC40 + D_8023EC48;
        D_801CE8F0 = func_0002d3e0(dx, dz) * 180.0f / D_8023EC40;
    }
}
