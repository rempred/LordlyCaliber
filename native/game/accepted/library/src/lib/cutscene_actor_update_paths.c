#include "game/cutscene_scene.h"

typedef float f32;
void *func_000016C4(void *ptr);
static inline void func_002a3a00(s32 i) {
    u8 *a = (u8 *)(&g_cutscene_scene_manager->field_0248[0x1C])[i];
    func_000016C4((*(void * *)((u8 *)(a) + (0x14))));
    func_000016C4((*(void * *)((u8 *)(a) + (0x18))));
    func_000016C4((*(void * *)((u8 *)(a) + (0x1C))));
    func_000016C4((&g_cutscene_scene_manager->field_0248[0x1C])[i]);
    (&g_cutscene_scene_manager->field_0248[0x1C])[i] = ((void *)0);
}
void cutscene_actor_update_paths(void) {
    s32 i;
    for (i = 0; i < 28; i++) {
        u8 *a = (u8 *)(&g_cutscene_scene_manager->field_0248[0x1C])[i];
        if (a != ((void *)0)) {
            u8 *u = (u8 *)g_cutscene_scene_manager->actors[i];
            s32 k = (*(s32 *)((u8 *)(a) + (4)));
            (*(s32 *)((u8 *)(a) + (4))) = k + 1;
            (*(f32 *)((u8 *)(u) + (0x11C))) = (*(f32 * *)((u8 *)(a) + (0x14)))[k];
            (*(f32 *)((u8 *)(u) + (0x120))) = (*(f32 * *)((u8 *)(a) + (0x18)))[k];
            (*(f32 *)((u8 *)(u) + (0x124))) = (*(f32 * *)((u8 *)(a) + (0x1C)))[k];
            if ((*(s32 *)((u8 *)(a) + (4))) == (*(s32 *)((u8 *)(a) + (0)))) {
                func_002a3a00(i);
            }
        }
    }
}
