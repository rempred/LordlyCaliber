#include "game/cutscene_scene.h"
#include "game/loader_scene.h"

typedef struct {
    s32 length, index;
    float *x, *y, *z;
    float *out_x, *out_y, *out_z;
} SamplePath;

void *resource_free(void *ptr);

static inline void func_002a3a00(s32 slot)
{
    SamplePath *path = (&g_cutscene_scene_manager->field_0248[28])[slot];

    resource_free(path->out_x);
    resource_free(path->out_y);
    resource_free(path->out_z);
    resource_free((&g_cutscene_scene_manager->field_0248[28])[slot]);
    (&g_cutscene_scene_manager->field_0248[28])[slot] = 0;
}

void cutscene_actor_update_paths(void)
{
    s32 slot;

    for (slot = 0; slot < 28; slot++) {
        SamplePath *path = (&g_cutscene_scene_manager->field_0248[28])[slot];
        if (path != 0) {
            struct BodyActor *actor = g_cutscene_scene_manager->actors[slot];
            s32 sample = path->index++;

            actor->x = path->out_x[sample];
            actor->y = path->out_y[sample];
            actor->z = path->out_z[sample];
            if (path->index == path->length) {
                func_002a3a00(slot);
            }
        }
    }
}
