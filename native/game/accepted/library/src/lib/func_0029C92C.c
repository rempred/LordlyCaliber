#include "game/loader_scene.h"
#include "common/types.h"

typedef struct {
    u8 pad00[0x168];
    void *slots[1];
} SceneSlots;

extern SceneSlots *g_cutscene_scene_manager;

s32 func_0029C92C(s32 index)
{
    return g_cutscene_scene_manager->slots[index] != 0;
}
