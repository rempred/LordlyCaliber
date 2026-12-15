/*
 * Start and poll cutscene map transitions. In mode 1, func_002B3798
 * includes the layer position and scale in the starting transform.
 * func_002B3704 frees both map images and the dispatch state.
 */
#include "common/types.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_edges.h"

typedef struct {
    u8 reserved_00[0x4C];
    void *field_4C;
    void *field_50;
    u8 reserved_54[0x7D8 - 0x54];
    float matrix[4][4];
    u8 reserved_818[0x10];
    s32 elapsed;
    s32 duration;
    u8 reserved_830[0xA];
    u8 field_83A, mode;
} DispatchState;

typedef struct {
    u8 reserved_00[0x40];
    float x, y;
    u8 reserved_48[0xC];
    float scale;
} DispatchPlacement;

#define DISPATCH_STATE ((DispatchState *)g_cutscene_dispatch_state)
#define PLACEMENT ((DispatchPlacement *)g_cutscene_scene_manager->field_1C58)

void *resource_free(void *ptr);
void guTranslate(void *matrix, float x, float y, float z);
void guScale(void *matrix, float x, float y, float z);
void func_00028740(void *left, void *right, void *result);
void guMtxL2F(float output[4][4], void *matrix);

void func_002B3704(void) {
    if (g_cutscene_dispatch_state != 0) {
        resource_free(DISPATCH_STATE->field_4C);
        resource_free(DISPATCH_STATE->field_50);
        resource_free(g_cutscene_dispatch_state);
        g_cutscene_dispatch_state = 0;
    }
}

void func_002B3754(u8 selector) {
    if (selector == 1) {
        g_cutscene_scene_manager->field_1C04[1] = DISPATCH_STATE->field_4C;
    } else {
        g_cutscene_scene_manager->field_1C04[1] = DISPATCH_STATE->field_50;
    }
}

void func_002B3798(u8 mode, u8 duration, u8 value)
{
    s32 scale[4][4], translation[4][4];
    s32 orientation = 1;
    DispatchState *state = DISPATCH_STATE;

    g_cutscene_scene_manager->field_1C04[1] = state->field_50;
    state->field_83A = value;
    state->elapsed = 0;
    state->duration = duration;
    DISPATCH_STATE->mode = mode;
    if (mode == orientation) {
        DispatchPlacement *record = PLACEMENT;
        guTranslate(translation, record->x, record->y, 0.0f);
        guScale(scale, record->scale, record->scale, record->scale);
        func_00028740(translation, scale, scale);
        func_00028740(scale, g_cutscene_dispatch_state, g_cutscene_dispatch_state);
        guMtxL2F(DISPATCH_STATE->matrix, g_cutscene_dispatch_state);
        PLACEMENT->scale = 1.0f;
        PLACEMENT->x = 0.0f;
        PLACEMENT->y = 0.0f;
    }
}

s32 func_002B38A0(void) {
    s32 duration = DISPATCH_STATE->duration;
    if (duration == 0) {
        return 0;
    }
    return duration == -1 ? -1 : 1;
}
