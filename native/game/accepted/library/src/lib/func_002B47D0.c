#include "game/cutscene_scene.h"

extern u8 *g_cutscene_dispatch_state;
extern u8 D_8022A997;
#include "game/boot_memory_copy.h"
void func_002B47D0(void) {
    u8 tmp[0x58];
    void *save;
    u8 i;
    g_cutscene_dispatch_state[0x838] = g_cutscene_dispatch_state[0x839];
    save = g_cutscene_scene_manager->field_1C04[D_8022A997 - 1];
    memcpy_aligned(tmp, (&g_cutscene_scene_manager->field_1C54)[D_8022A997 - 1], 0x58);
    for (i = D_8022A997 - 2; i >= g_cutscene_dispatch_state[0x838]; i--) {
        g_cutscene_scene_manager->field_1C04[i + 1] = g_cutscene_scene_manager->field_1C04[i];
        memcpy_aligned((&g_cutscene_scene_manager->field_1C54)[i + 1], (&g_cutscene_scene_manager->field_1C54)[i], 0x58);
    }
    memcpy_aligned((&g_cutscene_scene_manager->field_1C54)[g_cutscene_dispatch_state[0x838]], tmp, 0x58);
    g_cutscene_scene_manager->field_1C04[g_cutscene_dispatch_state[0x838]] = save;
}
