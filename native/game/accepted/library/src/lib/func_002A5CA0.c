#include "game/cutscene_scene.h"

void *func_000016C4(void *ptr);
void func_002A5CA0(void) {
    void **p = (void **)g_cutscene_scene_manager->field_0014;
    if (p != ((void *)0)) {
        func_000016C4(p[0]);
        func_000016C4(p[2]);
        func_000016C4(p[1]);
        func_000016C4(p);
        g_cutscene_scene_manager->field_0014 = 0;
    }
}
