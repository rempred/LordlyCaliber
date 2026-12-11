#include "game/cutscene_scene.h"

void *func_000016C4(void *ptr);

void cutscene_actor_free(int slot)
{
    int end;
    int index;

    if (slot == -1) {
        slot = 0;
        end = 28;
    } else {
        end = slot + 1;
    }
    index = slot;

    for (; index < end; index++) {
        if (g_cutscene_scene_manager->actors[index] != 0) {
            func_000016C4(g_cutscene_scene_manager->actors[index]);
            g_cutscene_scene_manager->actors[index] = 0;
        }
    }
}
