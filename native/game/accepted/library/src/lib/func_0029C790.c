#include "game/cutscene_scene.h"

typedef float f32;
void *func_000016C4(void *ptr);
typedef struct {
    s16 v[12];
} Steps29A;
extern Steps29A D_80239198;
s32 func_002A08C0(s32 i, s32 a, s32 b, s32 c, f32 x, f32 y, f32 z, s32 d, s32 e);
void func_0029C790(void) {
    Steps29A tab = D_80239198;
    u32 i;
    s16 *o;
    s16 v;
    for (i = 0; i < 28; i++) {
        o = (s16 *)g_cutscene_scene_manager->field_0168[i];
        if (o == ((void *)0)) {
            continue;
        }
        if (o[3] == 0) {
            o[1]--;
            o[3] = o[2];
            o[0] = v = o[0] + o[4];
            if (v < 0) {
                o[0] = v + 12;
            } else if (v >= 12) {
                o[0] = v - 12;
            }
            func_002A08C0(i, -1, -1, tab.v[o[0]], -1.0f, -1.0f, -1.0f, -1, 1);
            if (o[1] == 0) {
                func_000016C4(o);
                o = ((void *)0);
                g_cutscene_scene_manager->field_0168[i] = 0;
            }
        }
        if (o != ((void *)0)) {
            o[3]--;
        }
    }
}
