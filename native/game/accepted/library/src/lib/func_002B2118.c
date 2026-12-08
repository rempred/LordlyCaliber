#include "common/types.h"
extern void *resource_free(void *pointer);

extern u8 *g_cutscene_scene_manager;

void func_002B2118(void)
{
    void **group = *(void ***)(g_cutscene_scene_manager + 0x10);

    if (group != 0) {
        resource_free(group[1]);
        resource_free(group[2]);
        resource_free(group[3]);
        resource_free(group);
    }
}
