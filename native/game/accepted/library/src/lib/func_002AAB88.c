#include "game/cutscene_scene.h"

s16 func_002AAB88(s32 id, s32 mode) {
    s32 r = -1;
    s32 i;
    u8 *o;
    for (i = 0; i < 28; i++) {
        o = (u8 *)g_cutscene_scene_manager->actors[i];
        if (o == ((void *)0)) {
            if (mode != 1) {
                r = i;
            }
        } else if (o[0x147] == id) {
            if (mode == 1) {
                return i;
            }
            return -1;
        }
    }
    return r;
}
