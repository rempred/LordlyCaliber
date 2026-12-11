#include "common/types.h"
#include "game/cutscene_scene.h"

extern u8 *g_cutscene_dispatch_state;
extern void guTranslate(void *matrix, float x, float y, float z);
extern void guScale(void *matrix, float x, float y, float z);
extern void func_00028740(void *left, void *right, void *result);
extern void guMtxL2F(float output[4][4], void *matrix);

void func_002B3798(u8 mode, u8 duration, u8 value)
{
    s32 scale[4][4], translation[4][4];
    s32 orientation = 1;
    u8 *state = g_cutscene_dispatch_state;
    g_cutscene_scene_manager->field_1C04[1] = *(void **)(state + 0x50);
    state[0x83A] = value;
    {
        u8 *current = g_cutscene_dispatch_state;
        *(s32 *)(state + 0x828) = 0;
        *(s32 *)(state + 0x82C) = duration;
        current[0x83B] = mode;
    }
    if (mode == orientation) {
        u8 *record = (u8 *)g_cutscene_scene_manager->field_1C58;
        guTranslate(translation, *(float *)(record + 0x40), *(float *)(record + 0x44), 0.0f);
        guScale(scale, *(float *)(record + 0x54), *(float *)(record + 0x54), *(float *)(record + 0x54));
        func_00028740(translation, scale, scale);
        func_00028740(scale, g_cutscene_dispatch_state, g_cutscene_dispatch_state);
        guMtxL2F((float (*)[4])(g_cutscene_dispatch_state + 0x7D8), g_cutscene_dispatch_state);
        *(float *)((u8 *)g_cutscene_scene_manager->field_1C58 + 0x54) = 1.0f;
        *(float *)((u8 *)g_cutscene_scene_manager->field_1C58 + 0x40) = 0.0f;
        *(float *)((u8 *)g_cutscene_scene_manager->field_1C58 + 0x44) = 0.0f;
    }
}
