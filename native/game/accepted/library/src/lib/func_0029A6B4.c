#include "game/cutscene_scene.h"

typedef float f32;
void *func_000016C4(void *p);
typedef struct {
    s16 period;
    s16 count;
    s16 total;
    s16 pad;
    f32 delta;
} Drift29;
void func_0029A6B4(void) {
    s32 i;
    Drift29 *d;
    u8 *u;
    for (i = 0; i < 0x1C; i++) {
        d = (Drift29 *)g_cutscene_scene_manager->drifts[i];
        if (d == ((void *)0)) {
            continue;
        }
        if (++d->count == d->total) {
            func_000016C4(d);
            g_cutscene_scene_manager->drifts[i] = ((void *)0);
        } else {
            u = (u8 *)g_cutscene_scene_manager->actors[i];
            if (d->period == -1 || d->period - 1 == d->count % d->period) {
                (*(f32 *)((u8 *)(u) + (0x120))) += d->delta;
                if (!(u[0x145] & 4)) {
                    (*(f32 *)((u8 *)(u) + (0x128))) += d->delta;
                }
            }
        }
    }
}
