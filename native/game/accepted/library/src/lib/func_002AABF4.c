#include "game/cutscene_scene.h"

void *func_00001330(unsigned int size);
u8 *func_002AABF4(void) {
    u8 *p = g_cutscene_scene_manager->states;
    u8 i;
    if (p == ((void *)0)) {
        p = func_00001330(0x1D);
        g_cutscene_scene_manager->states = p;
        for (i = 0; i < 28; i++) {
            p[i] = 4;
        }
    }
    return p;
}
