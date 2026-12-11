#include "game/scene_projection.h"

typedef struct {
    double pi, fullTurn, aspect, centerX;
} ProjectionConstants;
extern const ProjectionConstants D_802391B0;

typedef float Matrix[4][4];
typedef SceneVec3f Vec3f;
extern void func_00020d40(Matrix, float, float, float, float, float, float, float, float, float);
extern void guMtxCatF(Matrix, Matrix, Matrix);
extern void func_002a3310(float, float, float, void *, void *);
extern float sinf(float);
extern float func_00020bf0(float);

void cutscene_camera_project_point(float *screen, Vec3f *point, Matrix model, Vec3f *at,
                   Vec3f *eye, Vec3f *up, float angle)
{
    Matrix view;
    Vec3f cameraPoint;
    float projection, sineDepth;

    func_00020d40(view, eye->x, eye->y, eye->z, at->x, at->y, at->z, up->x, up->y, up->z);
    guMtxCatF(model, view, view);
    func_002a3310(point->x, point->y, point->z, &cameraPoint, view);
    projection = (double)angle * D_802391B0.pi / D_802391B0.fullTurn;
    sineDepth = cameraPoint.z * sinf(projection);
    projection = sineDepth / func_00020bf0(projection);
    if (projection != 0.0f) {
        screen[0] = D_802391B0.centerX - (cameraPoint.x * 160.0f) / (projection * D_802391B0.aspect);
        screen[1] = 120.0f - (cameraPoint.y * 120.0f) / projection;
    } else {
        screen[0] = cameraPoint.x;
        screen[1] = cameraPoint.y;
    }
}
