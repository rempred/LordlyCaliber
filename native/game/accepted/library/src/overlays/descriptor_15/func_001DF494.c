#include "game/descriptor_15_image_scene.h"
#include "game/dispatch_view.h"

void guMtxIdent(void *matrix);

void func_001DF494(void)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    u16 normalization;

    func_000228d0(D_801969B0, &normalization, scene->camera.fovy, 4.0f / 3.0f,
                  scene->camera.near_plane, scene->camera.far_plane, 1.0f);
    COMBAT_DRAW_PAIR(0xDB0E0000, normalization);
    func_000210c0(D_801969B0 + 1, scene->camera.eye[0], scene->camera.eye[1], scene->camera.eye[2],
                  scene->camera.at[0], scene->camera.at[1], scene->camera.at[2], 0.0f, 1.0f, 0.0f);
    guMtxIdent(D_801969B0 + 2);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}
