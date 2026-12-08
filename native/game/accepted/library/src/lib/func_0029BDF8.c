#include "game/loader_scene.h"
#include "common/types.h"
extern u8 *g_cutscene_scene_manager;
void *resource_free(void *pointer);
void func_0029BDF8(s32 slot)
{
    s16 start, end, index, component;
    if (slot == -1) {
        start = 0;
        end = 30;
    } else {
        start = slot;
        end = slot + 1;
    }
    for (index = start; index < end; index++) {
        u8 *actor = ((u8 **)(g_cutscene_scene_manager + 0x18))[index];
        resource_free(((void **)(g_cutscene_scene_manager + 0x248))[index]);
        ((void **)(g_cutscene_scene_manager + 0x248))[index] = 0;
        if (actor) {
            for (component = 0; component < 3; component++)
                *(actor + component + 0x142) = 0xFF;
        }
    }
}
