#include "game/cutscene_scene.h"

extern u8 *g_cutscene_dispatch_state;
void func_002B3754(u8 k) {
    if (k == 1) {
        g_cutscene_scene_manager->field_1C04[1] = (*(void **)((u8 *)(g_cutscene_dispatch_state) + (0x4C)));
    } else {
        g_cutscene_scene_manager->field_1C04[1] = (*(void **)((u8 *)(g_cutscene_dispatch_state) + (0x50)));
    }
}
