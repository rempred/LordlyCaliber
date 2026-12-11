#include "game/cutscene_scene.h"

void *func_000016C4(void *ptr);
inline void func_002a3a00(s32 i) {
    u8 *a = (u8 *)(&g_cutscene_scene_manager->field_0248[0x1C])[i];
    func_000016C4((*(void * *)((u8 *)(a) + (0x14))));
    func_000016C4((*(void * *)((u8 *)(a) + (0x18))));
    func_000016C4((*(void * *)((u8 *)(a) + (0x1C))));
    func_000016C4((&g_cutscene_scene_manager->field_0248[0x1C])[i]);
    (&g_cutscene_scene_manager->field_0248[0x1C])[i] = ((void *)0);
}
