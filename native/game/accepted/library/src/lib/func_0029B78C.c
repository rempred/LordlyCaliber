#include "game/cutscene_scene.h"

void *func_00001330(unsigned int size);
void *func_000016C4(void *p);
void func_0029B78C(s32 *a) {
    s16 i = (*(s16 *)((u8 *)(a) + (2)));
    u8 *p;
    if (g_cutscene_scene_manager->field_1944[i] != ((void *)0)) {
        func_000016C4(g_cutscene_scene_manager->field_1944[i]);
    }
    p = func_00001330(7);
    g_cutscene_scene_manager->field_1944[i] = p;
    p[0] = a[7];
    p[1] = a[1];
    p[2] = a[2];
    p[3] = a[3];
    p[4] = a[4];
    p[5] = a[5];
    p[6] = a[6];
}
