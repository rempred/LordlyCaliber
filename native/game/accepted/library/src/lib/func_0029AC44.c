#include "game/cutscene_scene.h"

void *func_000016C4(void *p);
void func_0029AC44(s32 i) {
    s32 k;
    s32 end;
    if (i == -1) {
        i = 0;
        end = 30;
    } else {
        end = i + 1;
    }
    for (k = i; k < end; k++) {
        if (g_cutscene_scene_manager->edge_records[k] != ((void *)0)) {
            func_000016C4(g_cutscene_scene_manager->edge_records[k]);
            g_cutscene_scene_manager->edge_records[k] = ((void *)0);
        }
    }
}
