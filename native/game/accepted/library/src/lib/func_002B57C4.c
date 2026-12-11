#include "game/cutscene_scene.h"
#include "game/resource_dispatcher.h"
#include "common/types.h"

s32 func_002B57C4(s32 slot)
{
    u8 *record = (u8 *)(&g_cutscene_scene_manager->scores)[slot];
    return record[0x85];
}
