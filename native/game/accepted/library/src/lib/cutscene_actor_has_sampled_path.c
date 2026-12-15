/*
 * Test for an active sampled path in the actor slot for command 0x27.
 * The last sample clears this pointer in the scene manager.
 */
#include "game/cutscene_scene.h"
#include "game/loader_scene.h"
#include "common/types.h"

s32 func_002a3efc(s32 index)
{
    return (&g_cutscene_scene_manager->field_0248[0x1C])[index] != 0;
}
