#include "game/cutscene_scene.h"

typedef float f32;
extern u8 *g_cutscene_dispatch_state;
#include "game/boot_memory_copy.h"
void D_8022B414(s32 i);
typedef struct {
    u8 pad[0x40];
    s32 x40;
    s32 x44;
    s32 x48;
    s32 x4C;
    s32 x50;
    f32 scale;
} Obj2AE;
void D_80230DBC(s32 k);
void D_8022B414(s32 k);
void func_002B3D9C(void) {
    u8 i;
    Obj2AE *o = (Obj2AE *)g_cutscene_scene_manager->field_1C54;
    for (i = 0; i < 20; i++) {
        u8 *rec = g_cutscene_dispatch_state;
        CutsceneSceneManager *sc = g_cutscene_scene_manager;
        (*(void **)((u8 *)(rec + i * 4) + (0x58))) = sc->field_1C04[i];
        memcpy_aligned(rec + (i * 88 + 0xB8), (&sc->field_1C54)[i], 0x58);
    }
    g_cutscene_scene_manager->field_1C04[0] = (*(void **)((u8 *)(g_cutscene_dispatch_state) + (0x54)));
    o->x40 = 0;
    o->x44 = 0;
    o->x48 = 0;
    o->x4C = 0;
    o->x50 = 0;
    o->scale = 1.0f;
    g_cutscene_scene_manager->field_1C04[1] = g_cutscene_scene_manager->field_1C04[g_cutscene_dispatch_state[0x838]];
    memcpy_aligned(g_cutscene_scene_manager->field_1C58, (&g_cutscene_scene_manager->field_1C54)[g_cutscene_dispatch_state[0x838]], 0x58);
    {
        CutsceneSceneManager *sc = g_cutscene_scene_manager;
        for (i = 2; i < 20; i++) {
            o = (Obj2AE *)(&sc->field_1C54)[i];
            sc->field_1C04[i] = 0;
            o->x40 = 0;
            o->x44 = 0;
            o->x48 = 0;
            o->x4C = 0;
            o->x50 = 0;
            o->scale = 1.0f;
        }
    }
    ((u8 *)g_cutscene_scene_manager->field_1A44)[0x15] = 0;
    D_80230DBC(-1);
    D_8022B414(-1);
}
