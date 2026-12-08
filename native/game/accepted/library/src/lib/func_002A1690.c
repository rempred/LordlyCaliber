#include "game/loader_scene.h"
#include "common/types.h"
extern u8 *g_cutscene_scene_manager;
extern const double D_80239350;
void func_002A1690(s32 slot, s32 value)
{
    s16 start, end, index, component;
    if (slot == -1) {
        start = 0;
        end = 28;
    } else {
        start = slot;
        end = slot + 1;
    }
    for (index = start; index < end; index++) {
        u8 *actor = ((u8 **)(g_cutscene_scene_manager + 0x18))[index];
        if (actor) {
            for (component = 0; component < 3; component++)
                ((float *)(actor + 0x104))[component] = (float)value / D_80239350;
        }
    }
}
