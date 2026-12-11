#include "game/loader_scene.h"
#include "game/cutscene_scene.h"

void func_8022E9E8(void *actor);

void cutscene_actor_update_all(void)
{
    s16 index;

    if (g_cutscene_scene_manager->field_1CB1 != 0) {
        return;
    }

    for (index = 0; index < 28; index++) {
        void *actor = g_cutscene_scene_manager->actors[index];

        if (actor != 0) {
            func_8022E9E8(actor);
        }
    }

    for (index = 0; index < 30; index++) {
        void *sprite = g_cutscene_scene_manager->edge_records[index];

        if (sprite != 0) {
            func_8022EFB0(sprite);
        }
    }
}
