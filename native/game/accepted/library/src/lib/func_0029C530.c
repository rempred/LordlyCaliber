#include "game/cutscene_scene.h"

extern u8 D_801D082C;
void *func_000016C4(void *p);
void func_0029C530(void) {
    u32 i;
    for (i = 0; i < 20; i++) {
        if (g_cutscene_scene_manager->field_1BB4[i] != ((void *)0)) {
            func_000016C4(g_cutscene_scene_manager->field_1BB4[i]);
            g_cutscene_scene_manager->field_1BB4[i] = ((void *)0);
        }
    }
    D_801D082C = 0;
}
