#include "game/actor_queries.h"
#include "game/scene_projection.h"

typedef struct { float x, y; } ScreenPoint;
typedef SceneVec3f ProjectionVector;
typedef struct { s32 words[4][4]; } ProjectionMatrix;
typedef struct {
    u8 prefix[0x20];
    ProjectionMatrix matrix, copy, screen_matrix;
    u8 fieldsE0[0x1C];
    ScreenPoint screen;
    ProjectionVector scale;
    u8 fields110[0xC];
    ProjectionVector position;
    float alternate_y, angle, height_scale;
    u8 fields134[10];
    u8 transform_index, angle_index;
    u8 fields140[5];
    u8 flags;
} ProjectedActor;
void guScale(void *, float, float, float);
void guTranslate(void *, float, float, float);
void func_00028740(void *, void *, void *);

extern CamF63 D_8022A778;
extern float D_8022A984, D_8022A988, D_8022A98C, D_801D06FC;
extern ProjectionVector D_80243C00, D_80243C0C, D_80243C18;
float func_0002d3e0(float, float);
void func_00023018(void *, float, float, float);
void func_00020d40(float [4][4], float, float, float, float, float, float, float, float, float);
void guMtxF2L(float [4][4], void *);
void guMtxL2F(float [4][4], void *);

extern const double D_80243C28, D_80243C30, D_80243C38;

static inline void set_view_angles(CamF63 *camera)
{
    float dx = camera->at[0] - camera->eye[0];
    float dy = camera->at[1] - camera->eye[1];
    float dz = camera->at[2] - camera->eye[2];

    float a1;
    double pi;
    D_8022A98C = 0.0f;
    a1 = func_0002d3e0(__builtin_sqrtf(dz * dz + dx * dx), dy) * 180.0f;
    pi = D_80243C28;
    D_8022A984 = D_80243C30 - a1 / pi;
    D_8022A988 = (float)(func_0002d3e0(dx, dz) * 180.0f / pi) + -180.0f;
}

static inline void project_center(u32 i, ProjectionMatrix *composed)
{
    float matrix[4][4];
    ProjectionVector origin = D_80243C00;
    ScreenPoint center;
    ProjectedActor *destination = (ProjectedActor *)g_cutscene_scene_manager->actors[i];
    guMtxL2F(matrix, composed);
    cutscene_camera_project_point(&center.x, &origin, matrix,
                  (SceneVec3f *)D_8022A778.at, (SceneVec3f *)D_8022A778.eye,
                  (SceneVec3f *)D_8022A778.up, D_8022A778.fov);
    destination->screen.x = center.x;
    destination->screen.y = center.y;
}

static inline float view_yaw(CamF63 *camera)
{
    return func_0002d3e0(camera->eye[2] - camera->at[2],
                         camera->eye[0] - camera->at[0]) * 180.0f / D_80243C38;
}

float func_002AE654(ScreenPoint *scales, ScreenPoint *positions, ProjectionMatrix *camera_matrix)
{
    ProjectionMatrix scale, translation, composed, rotation, scene_scale;
    ScreenPoint sample;
    ProjectionVector horizontal = D_80243C0C, vertical = D_80243C18;
    u32 i;
    set_view_angles(&D_8022A778);
    guScale(&scene_scale, D_801D06FC, D_801D06FC, D_801D06FC);
    func_00023018(&rotation, D_8022A984, D_8022A988, D_8022A98C);

    for (i = 0; i < 28; i++) {
        ProjectedActor *actor = (ProjectedActor *)g_cutscene_scene_manager->actors[i];
        if (actor) {
            guScale(&scale, actor->scale.x, actor->scale.y, actor->scale.z);
            guTranslate(&translation, actor->position.x, 0.0f, actor->position.z);
            func_00028740(&scale, &translation, &composed);
            func_00028740(&composed, &scene_scale, &composed);
            func_00028740(&rotation, &composed, &composed);
            project_center(i, &composed);
            positions[i].x = actor->screen.x;
            positions[i].y = actor->screen.y;
            cutscene_camera_project_point_fixed(&horizontal, &sample.x, &composed, &D_8022A778);
            scales[i].x = __builtin_fabsf(sample.x - actor->screen.x) / horizontal.x;
            cutscene_camera_project_point_fixed(&vertical, &sample.x, &composed, &D_8022A778);
            scales[i].y = __builtin_fabsf(sample.y - actor->screen.y) / vertical.y;
        }
    }
    {
        float matrix[4][4];
        func_00020d40(matrix, D_8022A778.eye[0], D_8022A778.eye[1], D_8022A778.eye[2],
                     D_8022A778.at[0], D_8022A778.at[1], D_8022A778.at[2],
                     D_8022A778.up[0], D_8022A778.up[1], D_8022A778.up[2]);
        matrix[3][0] = matrix[3][1] = matrix[3][2] = 0;
        guMtxF2L(matrix, camera_matrix);
    }
    return view_yaw(&D_8022A778);
}
