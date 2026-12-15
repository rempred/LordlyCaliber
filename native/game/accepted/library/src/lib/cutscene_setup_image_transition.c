/*
 * Prepare the image and endpoint matrices for cutscene command 0x3A.
 * Combine camera rotation, size and XY placement for the target transform.
 */
#include "game/dispatch_edges.h"
#include "game/dispatch_transform.h"
#include "game/camera_f63_view.h"

typedef float FloatMatrix[4][4];
typedef struct {
    s32 matrix[4][4];
    u8 fields40[0x798 - 0x40];
    FloatMatrix target, start;
    float scale_x, scale_y;
    u8 fields820[0x18], slot;
} DispatchTransform;

#define TRANSFORM ((DispatchTransform *)g_cutscene_dispatch_state)

extern CamF63 D_8022A778;
extern float D_8022A984, D_8022A988, D_8022A98C;
extern const double D_80243CB0, D_80243CB8;
extern void func_002B3300(CamF63 *camera);
extern void func_00023018(void *matrix, float x, float y, float z);
extern void func_00028740(void *left, void *right, void *result);
extern void guScale(void *matrix, float x, float y, float z);
extern void guTranslate(void *matrix, float x, float y, float z);
extern void guMtxL2F(FloatMatrix output, void *matrix);
extern void guScaleF(FloatMatrix matrix, float x, float y, float z);

void func_002B3494(s32 slot, float x, float y, float unused_z, float width,
                   float height, s32 alpha, s32 flags)
{
    s32 matrix[4][4];
    float saved_x, saved_y, saved_z;
    void *image;

    TRANSFORM->slot = slot;
    image = func_002B22A4(0, alpha);
    g_cutscene_scene_manager->field_1C04[slot] = image;
    saved_x = D_8022A984;
    saved_y = D_8022A988;
    saved_z = D_8022A98C;
    func_002B3300(&D_8022A778);
    if ((flags & 8) == 0) {
        func_00023018(TRANSFORM, D_8022A984, D_8022A988, D_8022A98C);
        func_00023018(matrix, 0.0f, -90.0f, 5.0f);
    } else {
        func_00023018(TRANSFORM, D_8022A984, D_8022A988, D_8022A98C);
        func_00023018(matrix, 0.0f, 0.0f, -5.0f);
    }
    func_00028740(matrix, TRANSFORM, TRANSFORM);
    guScale(matrix, width / D_80243CB0 / TRANSFORM->scale_x,
            height / D_80243CB0 / TRANSFORM->scale_y, 1.0f);
    func_00028740(matrix, TRANSFORM, TRANSFORM);
    guTranslate(matrix, x, y, 0.0f);
    func_00028740(TRANSFORM, matrix, TRANSFORM);
    guMtxL2F(TRANSFORM->target, TRANSFORM);
    guScaleF(TRANSFORM->start, D_80243CB8 / TRANSFORM->scale_x,
             D_80243CB8 / TRANSFORM->scale_y, 1.0f);
    D_8022A984 = saved_x;
    D_8022A988 = saved_y;
    D_8022A98C = saved_z;
}
