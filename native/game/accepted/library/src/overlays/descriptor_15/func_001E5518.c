#include "game/dispatch_view.h"
#include "game/descriptor_15_image_resources.h"

void func_000225d0(void *, float, float, float, float, float, float, float);
void guTranslate(void *, float, float, float);
void guScale(void *, float, float, float);
void func_00023018(void *, float, float, float);

void func_001E5518(Descriptor15ImageLayer *transform)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
    guTranslate(D_801969B0 + 1, transform->translation[0], transform->translation[1], transform->translation[2]);
    guScale(D_801969B0 + 2, transform->scale[0], transform->scale[1], transform->scale[2]);
    func_00023018(D_801969B0 + 3, transform->rotation[0], transform->rotation[1], transform->rotation[2]);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
}
