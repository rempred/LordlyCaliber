#include "game/loader_scene.h"
#include "game/cutscene_scene.h"

typedef struct { s16 mode, progress, duration; float height; } HeightChange;
extern const double D_80239180, D_80239188;
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);

void func_0029A59C(s32 slot, s32 mode, s32 height, s32 duration)
{
    HeightChange *change;
    if ((change = (HeightChange *)g_cutscene_scene_manager->drifts[slot]) == 0)
        g_cutscene_scene_manager->drifts[slot] = resource_alloc(sizeof(*change));
    change = (HeightChange *)g_cutscene_scene_manager->drifts[slot];
    change->mode = mode;
    change->progress = 0;
    change->duration = duration;
    change->height = height;
    if (change->mode == -1) {
        u8 *actor = (u8 *)g_cutscene_scene_manager->actors[slot];
        float delta = change->height - *(float *)(actor + 0x120);
        if (D_80239180 <= delta || delta <= D_80239188) {
            change->height = delta / duration;
        } else {
            resource_free(change);
            g_cutscene_scene_manager->drifts[slot] = 0;
        }
    }
}
