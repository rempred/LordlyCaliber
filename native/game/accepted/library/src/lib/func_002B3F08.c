#include "game/cutscene_scene.h"

void *func_000016C4(void *ptr);
extern u8 *g_cutscene_dispatch_state;
extern u8 D_8022A997;
#include "game/boot_memory_copy.h"
void func_002B3F08(void) {
    u8 i;
    g_cutscene_scene_manager->field_1C04[1] = (*(void **)((u8 *)(g_cutscene_dispatch_state) + (0x4C)));
    for (i = 0; i < 20; i++) {
        CutsceneSceneManager *d = g_cutscene_scene_manager;
        d->field_1C04[i] = ((void **)(g_cutscene_dispatch_state + 0x58))[i];
        memcpy_aligned((&d->field_1C54)[i], g_cutscene_dispatch_state + 0xB8 + i * 0x58, 0x58);
    }
    if (g_cutscene_scene_manager->field_1A44 != ((void *)0)) {
        ((u8 *)g_cutscene_scene_manager->field_1A44)[0x15] = D_8022A997 - 2;
    }
    func_000016C4((*(void * *)((u8 *)(g_cutscene_dispatch_state) + (0x54))));
    (*(void * *)((u8 *)(g_cutscene_dispatch_state) + (0x54))) = ((void *)0);
}
