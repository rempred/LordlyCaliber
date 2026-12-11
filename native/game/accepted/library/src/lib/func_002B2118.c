#include "common/types.h"
#include "game/cutscene_scene.h"
extern void *resource_free(void *pointer);

void func_002B2118(void)
{
    void **group = (void **)g_cutscene_scene_manager->field_0010;

    if (group != 0) {
        resource_free(group[1]);
        resource_free(group[2]);
        resource_free(group[3]);
        resource_free(group);
    }
}
