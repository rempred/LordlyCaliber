#include "game/cutscene_scene.h"

typedef struct {
    u8 unk0[8];
    s16 h8;
    s16 hA;
} Pair29;
s32 func_0029BDC4(s32 i) {
    Pair29 *p = (Pair29 *)g_cutscene_scene_manager->field_0248[i];
    s32 r = 0;
    if (p != ((void *)0)) {
        r = p->hA != p->h8;
    }
    return r;
}
