#include "game/loader_scene.h"
#include "game/cutscene_scene.h"
extern const double D_80239350;
void cutscene_actor_set_scale(s32 slot, s32 value)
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
        u8 *actor = (u8 *)g_cutscene_scene_manager->actors[index];
        if (actor) {
            for (component = 0; component < 3; component++)
                ((float *)(actor + 0x104))[component] = (float)value / D_80239350;
        }
    }
}
