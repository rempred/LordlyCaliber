/*
 * Free a cutscene actor's three sampled coordinate arrays and path record.
 * Clear the path slot in the scene manager when the record is gone.
 */
#include "game/cutscene_scene.h"

void *resource_free(void *ptr);
inline void func_002a3a00(s32 i) {
    u8 *a = (u8 *)(&g_cutscene_scene_manager->field_0248[0x1C])[i];
    resource_free((*(void * *)((u8 *)(a) + (0x14))));
    resource_free((*(void * *)((u8 *)(a) + (0x18))));
    resource_free((*(void * *)((u8 *)(a) + (0x1C))));
    resource_free((&g_cutscene_scene_manager->field_0248[0x1C])[i]);
    (&g_cutscene_scene_manager->field_0248[0x1C])[i] = ((void *)0);
}
