#include "game/loader_scene.h"
#include "common/types.h"

typedef struct {
    u8 pad00[0x2B8];
    void *slots[1];
} SceneSlots;

extern SceneSlots *g_cutscene_scene_manager;

s32 func_002a3efc(s32 index)
{
    return g_cutscene_scene_manager->slots[index] != 0;
}
