#include "game/cutscene_scene.h"
#include "game/resource_dispatcher.h"
#include "common/types.h"

extern const double D_80243CC8, D_80243CD0, D_80243CD8, D_80243CE0;

typedef struct {
    u8 fields00[0x828];
    s32 elapsed;
    s32 field82C;
    s32 duration;
    u8 fields834[8];
    u8 mode;
} DispatchTransition;
typedef struct { u8 fields00[0x54]; float scale; } ScaledRecord;
extern DispatchTransition *g_cutscene_dispatch_state;

void func_002B3FE4(void)
{
    DispatchTransition *transition = g_cutscene_dispatch_state;
    if (transition->mode == 1) {
        s32 elapsed = transition->elapsed;
        s32 duration = transition->duration;
        float scale = D_80243CD0 - (elapsed * D_80243CC8 / duration);
        if (elapsed == duration) transition->mode += 2;
        ((ScaledRecord *)g_cutscene_scene_manager->field_1C58)->scale = scale;
        g_cutscene_dispatch_state->elapsed++;
    }
    transition = g_cutscene_dispatch_state;
    if (transition->mode == 2) {
        s32 elapsed = transition->elapsed;
        s32 duration = transition->duration;
        float scale = (elapsed * D_80243CD8 / duration) + D_80243CE0;
        if (elapsed == duration) transition->mode += 2;
        ((ScaledRecord *)g_cutscene_scene_manager->field_1C58)->scale = scale;
        g_cutscene_dispatch_state->elapsed++;
    }
}
