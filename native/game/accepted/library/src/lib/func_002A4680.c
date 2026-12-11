#include "game/cutscene_scene.h"

typedef struct {
    u8 unk0[0xC];
    void *data;
} Res2A3;
void *func_000016C4(void *p);
void func_002A4680(void);
void func_002A4680(void) {
    Res2A3 *r = (Res2A3 *)g_cutscene_scene_manager->field_1CA4;
    if (r != ((void *)0)) {
        func_000016C4(r->data);
        func_000016C4(r);
        g_cutscene_scene_manager->field_1CA4 = ((void *)0);
    }
}
