#ifndef OB64_GAME_SCENE_PROJECTION_H
#define OB64_GAME_SCENE_PROJECTION_H

#include "game/camera_f63_view.h"

typedef struct SceneVec3f {
    float x;
    float y;
    float z;
} SceneVec3f;

void func_001F1F20(void);
void D_801AEA90(void);
int battle_scene_get_secondary_child_alpha(int index);
void func_00210200(float *output, float *point, float matrix[4][4],
                   float *target, float *eye, float *up, float angle);

void cutscene_camera_project_point(float *screen, SceneVec3f *point, float model[4][4],
                   SceneVec3f *at, SceneVec3f *eye, SceneVec3f *up, float angle);
void cutscene_camera_project_point_fixed(SceneVec3f *point, float *screen, void *fixedModel, CamF63 *camera);

#endif
