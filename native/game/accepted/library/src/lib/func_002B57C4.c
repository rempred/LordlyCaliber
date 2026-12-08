#include "game/resource_dispatcher.h"
#include "common/types.h"

extern u8 *g_cutscene_scene_manager;

s32 func_002B57C4(s32 slot)
{
    u8 *record = ((u8 **)(g_cutscene_scene_manager + 0x19F4))[slot];
    return record[0x85];
}
