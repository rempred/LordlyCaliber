#include "common/types.h"

extern u8 *D_8022A970, *g_cutscene_scene_manager;
extern void guTranslate(void *matrix, float x, float y, float z);
extern void guScale(void *matrix, float x, float y, float z);
extern void func_00028740(void *left, void *right, void *result);
extern void guMtxL2F(float output[4][4], void *matrix);

void func_002B3798(u8 mode, u8 duration, u8 value)
{
    s32 scale[4][4], translation[4][4];
    s32 orientation = 1;
    u8 *state = D_8022A970;
    *(void **)(g_cutscene_scene_manager + 0x1C08) = *(void **)(state + 0x50);
    state[0x83A] = value;
    {
        u8 *current = D_8022A970;
        *(s32 *)(state + 0x828) = 0;
        *(s32 *)(state + 0x82C) = duration;
        current[0x83B] = mode;
    }
    if (mode == orientation) {
        u8 *record = *(u8 **)(g_cutscene_scene_manager + 0x1C58);
        guTranslate(translation, *(float *)(record + 0x40), *(float *)(record + 0x44), 0.0f);
        guScale(scale, *(float *)(record + 0x54), *(float *)(record + 0x54), *(float *)(record + 0x54));
        func_00028740(translation, scale, scale);
        func_00028740(scale, D_8022A970, D_8022A970);
        guMtxL2F((float (*)[4])(D_8022A970 + 0x7D8), D_8022A970);
        *(float *)(*(u8 **)(g_cutscene_scene_manager + 0x1C58) + 0x54) = 1.0f;
        *(float *)(*(u8 **)(g_cutscene_scene_manager + 0x1C58) + 0x40) = 0.0f;
        *(float *)(*(u8 **)(g_cutscene_scene_manager + 0x1C58) + 0x44) = 0.0f;
    }
}
