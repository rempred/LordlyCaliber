#include "game/resource_dispatcher.h"
#include "common/types.h"

extern u8 *g_cutscene_scene_manager;
extern s32 func_002a3198(s32 bank, s32 state, s32 cursor, s32 variant,
                         u8 *value0, u8 *value1, u8 *value2);

s32 func_002B6EDC(s32 slot)
{
    u8 *record = ((u8 **)(g_cutscene_scene_manager + 0x1AC0))[slot];
    u8 value0, value1, value2;

    return (u8)func_002a3198(*(s32 *)(record + 0x30), *(s16 *)(record + 0x42),
                             *(s32 *)(record + 0x34), record[0x4C],
                             &value0, &value1, &value2);
}
