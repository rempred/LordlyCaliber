#include "game/cutscene_scene.h"

void bzero(void *memory, s32 bytes);
typedef float f32;
void * func_00001330(unsigned int);
extern u8 D_8018FC19;
void guMtxIdent(u8 *e);
void func_002AF78C(void) {
    u8 *b;
    s16 i;
    if (D_8018FC19 == 0) {
        f32 one = 1.0f;
        u8 *buf;
        b = func_00001330(0x6E0);
        g_cutscene_scene_manager->field_1C54 = b;
        buf = b;
        bzero(buf, 0x6E0);
        for (i = 0; i < 20; i++) {
            CutsceneSceneManager *s = g_cutscene_scene_manager;
            u8 *e;
            (&s->field_1C54)[i] = e = buf + i * 0x58;
            (*(f32 *)((u8 *)(e) + (0x54))) = one;
            guMtxIdent((u8 *)(&g_cutscene_scene_manager->field_1C54)[i]);
        }
    }
}
