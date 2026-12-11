#include "game/cutscene_scene.h"

void *func_000016C4(void *p);
void cutscene_actor_clear_motion(s32 i) {
    func_000016C4(g_cutscene_scene_manager->motions[i]);
    g_cutscene_scene_manager->motions[i] = ((void *)0);
}
