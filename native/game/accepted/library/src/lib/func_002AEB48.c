#include "game/actor_queries.h"

typedef struct { float x, y; } ScreenPoint;
typedef struct { float x, y, z; } ProjectionVector;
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
typedef struct {
    ProjectionMatrix matrix;
    float position[2], offset_x, offset_y;
} ProjectionTransform;

typedef struct {
    QueryScene actor_list;
    u8 fields88[0x1C54 - sizeof(QueryScene)];
    ProjectionTransform *transforms[20];
} ProjectionScene;

#define SCENE ((ProjectionScene *)g_cutscene_scene_manager)
void guScale(void *, float, float, float);
void guTranslate(void *, float, float, float);
void guRotate(void *, float, float, float, float);
void func_00028740(void *, void *, void *);
float func_002AE654(ScreenPoint *, ScreenPoint *, ProjectionMatrix *);

typedef struct { s16 angles[10]; } ActorAngleOffsets;
extern ActorAngleOffsets D_80243C40;
extern const double D_80243C58;
float func_0029EAB0(float);
void euler_to_matrix_full(void *, float, float, float);
void memcpy_aligned(void *, const void *, s32);

static inline float actor_angle_offset(ProjectedActor *actor)
{
    ActorAngleOffsets offsets = D_80243C40;
    return offsets.angles[actor->angle_index];
}

void func_002AEB48(void)
{
    ProjectionMatrix combined, height, camera, facing, scale, translation, screen, pivot;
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
