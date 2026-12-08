#include "common/types.h"

extern u8 *g_cutscene_scene_manager;
void *resource_alloc(u32 bytes);
void *resource_load_decompressed(u32 key);

void func_002A5370(u8 alternate)
{
    void **resources;
    *(void ***)(g_cutscene_scene_manager + 0x14) = resource_alloc(3 * sizeof(void *));
    resources = *(void ***)(g_cutscene_scene_manager + 0x14);
    if (!alternate)
        resources[0] = resource_load_decompressed(0x01DEE82C);
    else
        resources[0] = resource_load_decompressed(0x01DF7BF8);
    resources[2] = resource_load_decompressed(0x01DC873E);
    resources[1] = resource_load_decompressed(0x01DCB92C);
}
