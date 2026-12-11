#include "game/cutscene_scene.h"

typedef struct {
    void *data;
    s16 h4;
} Grid29;
void *func_00001330(unsigned int size);
void *func_000016C4(void *p);
void func_0029B388(s32 a, s32 b);
void func_0029B5A4(void) {
    Grid29 *g;
    if (g_cutscene_scene_manager->grid != ((void *)0)) {
        func_000016C4(((Grid29 *)g_cutscene_scene_manager->grid)->data);
        func_000016C4(g_cutscene_scene_manager->grid);
    }
    g = func_00001330(8);
    g_cutscene_scene_manager->grid = g;
    g->h4 = -1;
    func_0029B388(0xA0, 0x78);
}
