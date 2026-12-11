#include "game/cutscene_scene.h"
#include "game/ovl04_window.h"

void *func_000016C4(void *ptr);
void bzero(void *p, s32 n);
void func_0029D8BC(void) {
    u8 i;
    for (i = 0; i < 0x1C; i++) {
        func_000016C4(g_cutscene_scene_manager->actors[i]);
        func_000016C4(g_cutscene_scene_manager->motions[i]);
        func_000016C4(g_cutscene_scene_manager->field_0168[i]);
        func_000016C4(g_cutscene_scene_manager->field_0248[i]);
        func_000016C4((&g_cutscene_scene_manager->field_0248[28])[i]);
        func_000016C4(g_cutscene_scene_manager->drifts[i]);
        func_000016C4((&g_cutscene_scene_manager->field_0168[28])[i]);
        func_000016C4((&g_cutscene_scene_manager->actors[28])[i]);
    }
    bzero(g_cutscene_scene_manager->actors, 0x70);
    bzero(g_cutscene_scene_manager->motions, 0x70);
    bzero(g_cutscene_scene_manager->field_0168, 0x70);
    bzero(g_cutscene_scene_manager->field_0248, 0x70);
    bzero(&g_cutscene_scene_manager->field_0168[28], 0x70);
    bzero(&g_cutscene_scene_manager->field_0248[28], 0x70);
    bzero(g_cutscene_scene_manager->drifts, 0x70);
    bzero(&g_cutscene_scene_manager->actors[28], 0x70);
    D_8019F3CC();
}
void func_0029D8BC(void);
