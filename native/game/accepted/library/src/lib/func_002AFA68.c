#include "game/resource_dispatcher.h"
#include "game/dispatch_view.h"

typedef float Matrix[4][4];
extern const double D_80243C60, D_80243C68, D_80243C70;
extern u8 D_8022A997;
extern u8 *g_cutscene_scene_manager;
extern float __builtin_sqrtf(float value);
extern double tan(double radians);
extern void func_00022e90(Matrix, float, float, float);
extern void guTranslateF(Matrix, float, float, float);
extern void guScaleF(Matrix, float, float, float);
extern void guMtxCatF(Matrix, Matrix, Matrix);
extern void guMtxF2L(Matrix, void *);

void func_002AFA68(void)
{
    Matrix transform, adjustment;
    float tangent, dx, dy, dz;
    s32 index;
    tangent = D_8022A720.fovy;
    tangent *= D_80243C60;
    tangent /= D_80243C68;
    tangent = tan(tangent);
    dx = D_8022A720.eye[0] - D_8022A720.at[0];
    dy = D_8022A720.eye[1] - D_8022A720.at[1];
    dz = D_8022A720.eye[2] - D_8022A720.at[2];
    if ((dx != 0.0f) | (dy != 0.0f)) {
        dz = dz * dz + dy * dy + dx * dx;
        dz = __builtin_sqrtf(dz);
    }
    tangent *= dz;
    dy = tangent / D_80243C70;
    for (index = 0; index < D_8022A997 + 1; index++) {
        u8 *record = ((u8 **)(g_cutscene_scene_manager + 0x1C54))[index];
        func_00022e90(transform, *(float *)(record + 0x48), *(float *)(record + 0x4C), 0.0f);
        guTranslateF(adjustment, *(float *)(record + 0x40), *(float *)(record + 0x44), *(float *)(record + 0x50));
        guMtxCatF(transform, adjustment, transform);
        guScaleF(adjustment, dy, dy, dy);
        guMtxCatF(transform, adjustment, transform);
        guMtxF2L(transform, record);
    }
}
