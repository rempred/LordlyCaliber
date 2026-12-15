/*
 * Project cutscene actors into screen space and build their draw matrices.
 * func_002AEFB8 draws the scene by layer, then handles transitions,
 * panels and the frame's matrix and vertex counts.
 */
#include "game/actor_queries.h"
#include "game/battle_scene.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_memory_copy.h"
#include "game/camera_f63_view.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_view.h"
#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"
#include "game/scene_projection.h"

typedef struct { float x, y; } ScreenPoint;

typedef struct {
    u8 prefix[0x20];
    DispatchMatrix matrix, copy, screen_matrix;
    u8 fieldsE0[0x1C];
    ScreenPoint screen;
    SceneVec3f scale;
    u8 fields110[0xC];
    SceneVec3f position;
    float alternate_y, angle, height_scale;
    u8 fields134[10];
    u8 transform_index, angle_index;
    u8 fields140[5];
    u8 flags;
} ProjectedActor;

typedef struct {
    DispatchMatrix matrix;
    float position[2], offset_x, offset_y;
} ProjectionTransform;

typedef struct {
    u8 pad0000[0x1C54];
    ProjectionTransform *transforms[20];
} ProjectionScene;

typedef struct { s16 angles[10]; } ActorAngleOffsets;

extern int D_801CEAB0;
extern const float D_801CE8E4;
extern float D_801D06FC;
extern float D_8022A984;
extern float D_8022A988;
extern float D_8022A98C;
extern const double D_80243BF0;
extern const double D_80243BF8;
extern CamF63 D_8022A778;
extern SceneVec3f D_80243C00;
extern SceneVec3f D_80243C0C;
extern SceneVec3f D_80243C18;
extern const double D_80243C28;
extern const double D_80243C30;
extern const double D_80243C38;
extern ActorAngleOffsets D_80243C40;
extern const double D_80243C58;
extern u16 gCardMatrixCount;
extern u16 D_800E79E0;
extern CombatDrawVertex *D_80197178;
extern u8 D_800A81F0;
extern u8 D_8022A996;
extern u8 D_801CEAA8;
extern u8 D_801CEAA9;
extern u8 D_801CEAAA;
extern u8 D_801CEAAB;
extern u8 D_8022A997;
extern s8 D_801CFC70;

void func_002B8610(void);
void *resource_free(void *ptr);
void battle_art_free_scene_tables(void);
void func_00205228(void);
void func_00204F2C(void);
void func_002057DC(void);
float __builtin_sqrtf(float value);
float func_0002d3e0(float x, float y);
void guScale(void *, float, float, float);
void guTranslate(void *, float, float, float);
void func_00028740(void *, void *, void *);
void func_00023018(void *, float, float, float);
void func_00020d40(float [4][4], float, float, float, float, float, float, float, float, float);
void guMtxF2L(float [4][4], void *);
void guMtxL2F(float [4][4], void *);
f32 func_0029EAB0(f32 y);
void guRotate(void *, float, float, float, float);
void euler_to_matrix_full(void *, float, float, float);
void func_0000377C(void), func_0025FCB4(void);
s16 func_0029D634(void);
void func_001F8BDC(u8 value);
void func_0029B660(void), func_002A2AD0(void);

void func_002AE3C0(DispatchView *view)
{
    dispatch_emit_view(view);
}

void func_002AE4DC(void)
{
    D_801CEAB0 = 1;
    func_002B8610();
    D_801D06FC = D_801CE8E4;
}

void func_002AE510(void) {
    battle_art_free_scene_tables();
    func_00205228();
    func_00204F2C();
    func_002057DC();
    resource_free(g_battle_scene_context);
    g_battle_scene_context = 0;
}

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

static inline void project_center(u32 i, DispatchMatrix *composed)
{
    float matrix[4][4];
    SceneVec3f origin = D_80243C00;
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

static float func_002AE654(ScreenPoint *scales, ScreenPoint *positions, DispatchMatrix *camera_matrix)
{
    DispatchMatrix scale, translation, composed, rotation, scene_scale;
    ScreenPoint sample;
    SceneVec3f horizontal = D_80243C0C, vertical = D_80243C18;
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

void func_002AEAA8(u8 *record, f32 delta)
{
    ActorAngleOffsets offsets = D_80243C40;
    ProjectedActor *actor = (ProjectedActor *)record;

    func_0029EAB0(offsets.angles[actor->angle_index] + actor->angle + delta);
}

#define SCENE ((ProjectionScene *)g_cutscene_scene_manager)

static inline float actor_angle_offset(ProjectedActor *actor)
{
    ActorAngleOffsets offsets = D_80243C40;
    return offsets.angles[actor->angle_index];
}

static void func_002AEB48(void)
{
    DispatchMatrix combined, height, camera, facing, scale, translation, screen, pivot;
    ScreenPoint scales[28], positions[28];
    float view_angle = func_002AE654(scales, positions, &camera);
    u32 i;
    for (i = 0; i < 28; i++) {
        ProjectedActor *actor = (ProjectedActor *)g_cutscene_scene_manager->actors[i];
        if (actor) {
            s32 slot = actor->transform_index;
            ProjectionTransform *transform;
            float angle;
            guScale(&scale, actor->scale.x * scales[i].x, actor->scale.y * scales[i].y,
                    actor->scale.z);
            guTranslate(&translation, 0.0f, actor->position.y, 0.0f);
            func_00028740(&scale, &translation, &combined);
            transform = SCENE->transforms[slot];
            euler_to_matrix_full(&pivot, -transform->offset_x, -transform->offset_y, 0.0f);
            func_00028740(&combined, &pivot, &combined);
            guTranslate(&screen, positions[i].x + -160.0f, positions[i].y + -120.0f, 0.0f);
            func_00028740(&combined, &screen, &combined);
            func_00028740(&combined, SCENE->transforms[slot], &actor->screen_matrix);
            angle = actor_angle_offset(actor);
            angle = func_0029EAB0(angle + actor->angle + view_angle);
            guScale(&height, 1.0f, actor->height_scale, 1.0f);
            if ((0.0f < angle) & (angle <= 180.0f)) {
                guRotate(&combined, 90.0f, 1.0f, 0.0f, 0.0f);
                guRotate(&facing, -actor->angle, 0.0f, 1.0f, 0.0f);
            } else {
                guRotate(&combined, -90.0f, 1.0f, 0.0f, 0.0f);
                guRotate(&facing, -actor->angle + D_80243C58, 0.0f, 1.0f, 0.0f);
            }
            func_00028740(&height, &combined, &combined);
            func_00028740(&combined, &facing, &combined);
            func_00028740(&combined, &camera, &combined);
            if (!(actor->flags & 2)) {
                func_00028740(&combined, &actor->screen_matrix, &actor->matrix);
            } else {
                if (!(actor->flags & 4))
                    guTranslate(&translation, 0.0f, actor->alternate_y, 0.0f);
                else
                    guTranslate(&translation, 0.0f, actor->alternate_y + actor->position.y, 0.0f);
                func_00028740(&scale, &translation, &facing);
                func_00028740(&facing, &pivot, &facing);
                func_00028740(&facing, &screen, &facing);
                func_00028740(&facing, SCENE->transforms[slot], &facing);
                func_00028740(&combined, &facing, &actor->matrix);
            }
            memcpy_aligned(&actor->copy, &actor->matrix, sizeof(actor->matrix));
        }
    }
}

static inline void begin_buffers(void)
{
    D_801969B0 = (DispatchMatrix *)g_active_frame_buffers->matrix_slots + gCardMatrixCount;
    D_80197178 = (CombatDrawVertex *)g_active_frame_buffers->slot4 + D_800E79E0;
}

static inline void finish_buffers(void)
{
    gCardMatrixCount += D_801969B0 - ((DispatchMatrix *)g_active_frame_buffers->matrix_slots + gCardMatrixCount);
    D_800E79E0 += D_80197178 - ((CombatDrawVertex *)g_active_frame_buffers->slot4 + D_800E79E0);
}

void func_002AEFB8(void)
{
    s32 layer;
    s32 count;
    D_8022A996 = D_800A81F0;
    begin_buffers();
    func_0029D2B4();
    if (D_801CFC70 >= 0) {
        func_0000377C();
        func_0025FCB4();
    }
    func_002AFA68();
    func_002AEB48();
    count = func_0029D634();
    dispatch_emit_view(&D_8022A720);
    for (layer = 0; layer < D_8022A997; layer++) func_002B04FC(layer, count);
    func_001F8BDC(D_801CEAA8);
    func_001F8BDC(D_801CEAA9);
    func_001F8BDC(D_801CEAAA);
    func_001F8BDC(D_801CEAAB);
    cutscene_edges_update();
    if (SCENE->transforms[0]) {
        memcpy_aligned(D_801969B0, SCENE->transforms[D_8022A997], 64);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    func_0029B660();
    func_002a4044();
    g_panel_list->fieldD2 = 0;
    finish_buffers();
    panel_list_draw();
    begin_buffers();
    g_panel_list->fieldD2 = 1;
    func_002A2AD0();
    finish_buffers();
}

void func_002AF3EC(s32 idx, s32 v) {
    s16 i;
    s16 s;
    s16 end;
    if (idx == -1) {
        s = 0;
        end = 28;
    } else {
        s = idx;
        end = idx + 1;
    }
    for (i = s; i < end; i++) {
        u8 *u = (u8 *)g_cutscene_scene_manager->actors[i];
        if (u != 0) {
            u[0x13E] = v;
        }
    }
}
