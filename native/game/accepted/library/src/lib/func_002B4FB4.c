#include "game/cutscene_scene.h"

typedef float f32;
void *func_000016C4(void *ptr);
void func_002B3FE4(void);
typedef struct {
    f32 dx;
    f32 dy;
    s32 n;
    s32 i;
} Move2AE;
void func_002B3FE4(void);
void func_002B4FB4(void) {
    Move2AE *m;
    u8 *o;
    if (g_cutscene_scene_manager->field_1A4C != ((void *)0)) {
        func_002B3FE4();
        m = (Move2AE *)g_cutscene_scene_manager->field_1A4C;
        if (m->i == m->n) {
            func_000016C4(m);
            g_cutscene_scene_manager->field_1A4C = ((void *)0);
        } else {
            m->i++;
            (*(f32 *)((u8 *)(g_cutscene_scene_manager->field_1C58) + (0x40))) += m->dx;
            (*(f32 *)((u8 *)(g_cutscene_scene_manager->field_1C58) + (0x44))) += m->dy;
        }
    }
}
