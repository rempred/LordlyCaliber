#include "game/cutscene_scene.h"

void *func_000016C4(void *p);
void func_0029B9E0(s32 i) {
    if (g_cutscene_scene_manager->field_1944[i] != ((void *)0)) {
        func_000016C4(g_cutscene_scene_manager->field_1944[i]);
        g_cutscene_scene_manager->field_1944[i] = ((void *)0);
    }
}
