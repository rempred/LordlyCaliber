#include "game/cutscene_scene.h"

typedef float f32;
void *func_00001330(unsigned int size);
void cutscene_camera_init_transform(void);
extern f32 D_801CE8CC;
extern f32 D_801CE8D0;
extern f32 D_801CE8D4;
extern f32 D_801CE8D8;
extern f32 D_801CE8DC;
extern f32 D_801CE8E0;
extern f32 D_801CE8E8;
extern f32 D_8022A720;
extern f32 D_8022A734;
extern f32 D_8022A738;
extern f32 D_8022A73C;
extern f32 D_8022A740;
extern f32 D_8022A744;
extern f32 D_8022A748;
void cutscene_camera_init_transform(void) {
    f32 *t;
    D_8022A720 = D_801CE8E8;
    D_8022A734 = D_801CE8CC;
    D_8022A738 = D_801CE8D0;
    D_8022A73C = D_801CE8D4;
    D_8022A740 = D_801CE8D8;
    D_8022A744 = D_801CE8DC;
    D_8022A748 = D_801CE8E0;
    t = func_00001330(0x4C);
    g_cutscene_scene_manager->transform = t;
    t[0] = t[9] = 1.0f;
    t[1] = t[10] = 1.0f;
    t[2] = t[11] = 1.0f;
    t[6] = t[15] = 0.0f;
    t[7] = t[16] = 0.0f;
    t[8] = t[17] = 0.0f;
    t[3] = t[12] = 0.0f;
    t[4] = t[13] = 0.0f;
    t[5] = t[14] = -50.0f;
    *(s16 *)&t[18] = 0;
}
