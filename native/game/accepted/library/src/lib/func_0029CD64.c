#include "game/loader_scene.h"
#include "game/scene_projection.h"

typedef struct {
    double pi, fullTurn, aspect, centerX;
} ProjectionConstants;
extern const ProjectionConstants D_802391E0, D_80239200;

typedef float Matrix[4][4];
typedef struct Vec3f { float x, y, z; } Vec3f;
extern void func_00020d40(Matrix, float, float, float, float, float, float, float, float, float);
extern void guMtxCatF(Matrix, Matrix, Matrix);
extern void func_002a3310(float, float, float, void *, void *);
extern float sinf(float);
extern float func_00020bf0(float);

static __inline__ void project_point(float *screen, Vec3f *point, Matrix model, Vec3f *at,
                   Vec3f *eye, Vec3f *up, float angle, const ProjectionConstants *constants)
{
    Matrix view;
    Vec3f cameraPoint;
    float projection, sineDepth;

    func_00020d40(view, eye->x, eye->y, eye->z, at->x, at->y, at->z, up->x, up->y, up->z);
    guMtxCatF(model, view, view);
    func_002a3310(point->x, point->y, point->z, &cameraPoint, view);
    projection = (double)angle * constants->pi / constants->fullTurn;
    sineDepth = cameraPoint.z * sinf(projection);
    projection = sineDepth / func_00020bf0(projection);
    if (projection != 0.0f) {
        screen[0] = constants->centerX - (cameraPoint.x * 160.0f) / (projection * constants->aspect);
        screen[1] = 120.0f - (cameraPoint.y * 120.0f) / projection;
    } else {
        screen[0] = cameraPoint.x;
        screen[1] = cameraPoint.y;
    }
}

extern void guMtxL2F(Matrix model, void *fixed);
extern unsigned char D_8018FC19;
extern unsigned char *g_cutscene_scene_manager;
extern float D_801D0710, D_801D0720, D_801D072C, D_801D0704;
extern float D_801D0730, D_801D083C, D_801D0700;
extern const Vec3f D_802391D0;
extern CamF63 D_8022A720;

void func_0029CD64(Vec3f *position, float *out, void *transform)
{
    Matrix model;
    float screen[2];
    guMtxL2F(model, transform);
    if (D_8018FC19 == 2) {
        Vec3f eye = { D_801D0720, D_801D072C, D_801D0704 };
        Vec3f at = { D_801D0730, D_801D083C, D_801D0700 };
        Vec3f up = D_802391D0;
        project_point(screen, position, model, &at, &eye, &up, D_801D0710, &D_802391E0);
        out[0] = screen[0] + *(float *)(*(unsigned char **)(g_cutscene_scene_manager + 0x19F0) + 0x30);
        out[1] = (240.0f - screen[1]) - *(float *)(*(unsigned char **)(g_cutscene_scene_manager + 0x19F0) + 0x34);
    } else {
        project_point(screen, position, model, (Vec3f *)D_8022A720.at, (Vec3f *)D_8022A720.eye,
                      (Vec3f *)D_8022A720.up, D_8022A720.fov, &D_80239200);
        out[0] = screen[0];
        out[1] = 240.0f - screen[1];
    }
}
