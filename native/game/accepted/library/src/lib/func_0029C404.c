#include "game/cutscene_scene.h"

typedef struct {
    s16 total;
    s16 t;
    u8 cur[3];
    u8 from[3];
    u8 to[3];
} Fade29;
extern u8 D_801D0828;
extern u8 D_801D0829;
extern u8 D_801D082A;
void func_0029C404(void) {
    u32 i;
    s32 k;
    Fade29 *f;
    void *p;
    for (i = 0; i < 20; i++) {
        p = g_cutscene_scene_manager->field_1BB4[i];
        if (p == ((void *)0)) {
            continue;
        }
        f = p;
        if (f->t == f->total) {
            for (k = 0; k < 3; k++) {
                f->cur[k] = f->to[k];
            }
        } else if (f->t < f->total) {
            f->t++;
            for (k = 0; k < 3; k++) {
                f->cur[k] = f->from[k] - (f->from[k] - f->to[k]) * f->t / f->total;
            }
        }
    }
    p = g_cutscene_scene_manager->field_1BB4[0];
    if (p != ((void *)0)) {
        f = p;
        D_801D0828 = f->cur[0];
        D_801D0829 = f->cur[1];
        D_801D082A = f->cur[2];
    }
}
