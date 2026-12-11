#include "game/descriptor_15_image_state.h"
#include "game/dispatch_view.h"

void func_000225d0(void *matrix, float left, float right, float bottom, float top,
                   float near_plane, float far_plane, float scale);
void guTranslate(void *matrix, float x, float y, float z);

void func_001D91CC(void)
{
    Descriptor15ImageState *scene = D_801B848C;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    func_000210c0(D_801969B0 + 1,
                 scene->eye[0], scene->eye[1], scene->eye[2], 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    guTranslate(D_801969B0 + 2, 0.0f, 20.0f, 0.0f);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}
