#include "game/cutscene_scene.h"

typedef struct {
    void *data;
    s16 h4;
} Grid29;
void *func_000016C4(void *p);
void D_801C22E8(s32 a);
void func_0029B60C(void) {
    if (g_cutscene_scene_manager->grid != ((void *)0)) {
        func_000016C4(((Grid29 *)g_cutscene_scene_manager->grid)->data);
        func_000016C4(g_cutscene_scene_manager->grid);
        g_cutscene_scene_manager->grid = ((void *)0);
        D_801C22E8(1);
    }
}
