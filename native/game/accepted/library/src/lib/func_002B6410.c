#include "game/cutscene_scene.h"

void *func_000016C4(void *ptr);
void func_002B3D9C(void);
void func_002B47D0(void);
void func_002B6410(void) {
    s32 *p = (s32 *)g_cutscene_scene_manager->field_1A44;
    if (p != ((void *)0)) {
        if (((u8 *)p)[0x14] == 0) {
            if (p[0] > p[1]) {
                return;
            }
            if (p[0] == p[1]) {
                func_002B3D9C();
            }
            p[0]++;
        } else {
            if (p[0] == 0) {
                func_002B47D0();
                func_000016C4(p);
                g_cutscene_scene_manager->field_1A44 = ((void *)0);
                return;
            }
            p[0]--;
        }
    }
}
