#include "game/cutscene_scene.h"

void *func_000016C4(void *p);
void func_002AC11C(void) {
    func_000016C4(g_cutscene_scene_manager->transform);
    g_cutscene_scene_manager->transform = ((void *)0);
}
