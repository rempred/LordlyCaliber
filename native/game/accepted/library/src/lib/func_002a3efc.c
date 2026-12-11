#include "game/cutscene_scene.h"
#include "game/loader_scene.h"
#include "common/types.h"

s32 func_002a3efc(s32 index)
{
    return (&g_cutscene_scene_manager->field_0248[0x1C])[index] != 0;
}
