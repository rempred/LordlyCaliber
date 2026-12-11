#include "game/cutscene_scene.h"

extern u8 *g_cutscene_dispatch_state;
extern u8 D_8022A997;
#include "game/boot_memory_copy.h"
void func_002B461C(void) {
    u8 tmp[0x58];
    void *save;
    u8 i;
    for (i = 0; i < 28; i++) {
        u8 *o = (u8 *)g_cutscene_scene_manager->actors[i];
        if (o != ((void *)0) && o[0x13E] >= g_cutscene_dispatch_state[0x838]) {
            o[0x13E]--;
        }
    }
    for (i = 0; i < 30; i++) {
        u8 *o = (u8 *)g_cutscene_scene_manager->edge_records[i];
        if (o != ((void *)0) && g_cutscene_dispatch_state[0x838] < o[0x4A]) {
            o[0x4A]--;
        }
    }
    save = g_cutscene_scene_manager->field_1C04[g_cutscene_dispatch_state[0x838]];
    memcpy_aligned(tmp, (&g_cutscene_scene_manager->field_1C54)[g_cutscene_dispatch_state[0x838]], 0x58);
    for (i = g_cutscene_dispatch_state[0x838]; i < D_8022A997 - 1; i++) {
        g_cutscene_scene_manager->field_1C04[i] = g_cutscene_scene_manager->field_1C04[i + 1];
        memcpy_aligned((&g_cutscene_scene_manager->field_1C54)[i], (&g_cutscene_scene_manager->field_1C54)[i + 1], 0x58);
    }
    g_cutscene_scene_manager->field_1C04[D_8022A997 - 1] = save;
    memcpy_aligned((&g_cutscene_scene_manager->field_1C54)[D_8022A997 - 1], tmp, 0x58);
    g_cutscene_dispatch_state[0x839] = g_cutscene_dispatch_state[0x838];
    g_cutscene_dispatch_state[0x838] = D_8022A997 - 1;
}
