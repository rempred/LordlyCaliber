#include "game/cutscene_scene.h"

s32 func_002B5D58(void) {
    s32 *p = (s32 *)g_cutscene_scene_manager->field_1A44;
    if (p != ((void *)0)) {
        return p[0] <= p[1];
    }
    return 0;
}
