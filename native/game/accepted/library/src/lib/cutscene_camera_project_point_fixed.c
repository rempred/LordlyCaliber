#include "game/scene_projection.h"

typedef struct {
    double pi, fullTurn, aspect, centerX;
} ProjectionConstants;
extern const ProjectionConstants D_80239330;

typedef float Matrix[4][4];
typedef SceneVec3f Vec3f;
extern void func_00020d40(Matrix, float, float, float, float, float, float, float, float, float);
extern void guMtxCatF(Matrix, Matrix, Matrix);
extern void func_002a3310(float, float, float, void *, void *);
extern float sinf(float);
extern float func_00020bf0(float);
extern void guMtxL2F(Matrix, void *);

void cutscene_camera_project_point_fixed(Vec3f *point, float *screen, void *fixedModel, CamF63 *camera)
{
    Matrix model, view;
    Vec3f cameraPoint;
    float angle, projection, sineDepth;

    guMtxL2F(model, fixedModel);
    angle = camera->fov;
    func_00020d40(view, camera->eye[0], camera->eye[1], camera->eye[2],
                  camera->at[0], camera->at[1], camera->at[2],
                  camera->up[0], camera->up[1], camera->up[2]);
    guMtxCatF(model, view, view);
    func_002a3310(point->x, point->y, point->z, &cameraPoint, view);
    projection = (double)angle * D_80239330.pi / D_80239330.fullTurn;
    sineDepth = cameraPoint.z * sinf(projection);
    projection = sineDepth / func_00020bf0(projection);
    if (projection != 0.0f) {
        screen[0] = D_80239330.centerX - (cameraPoint.x * 160.0f) / (projection * D_80239330.aspect);
        screen[1] = 120.0f - (cameraPoint.y * 120.0f) / projection;
    } else {
        screen[0] = cameraPoint.x;
        screen[1] = cameraPoint.y;
    }
}
