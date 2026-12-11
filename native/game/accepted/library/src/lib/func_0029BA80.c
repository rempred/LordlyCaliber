#include "game/cutscene_scene.h"

void *func_00001330(unsigned int);
void *func_000016C4(void *ptr);
void func_0029BA80(s32 i, s32 r, s32 g, s32 b, s32 a0, s32 a1, s32 a2, s32 dur, s32 time) {
    s16 j;
    s16 end;
    u8 *rec;
    j = 0;
    end = 0x1C;
    if (i != -1) {
        j = i;
        end = i + 1;
    }
    for (; j < end; j++) {
        if (g_cutscene_scene_manager->field_0248[j] != ((void *)0)) {
            func_000016C4(g_cutscene_scene_manager->field_0248[j]);
        }
        if (i != -1 || g_cutscene_scene_manager->actors[j] != ((void *)0)) {
            rec = func_00001330(0xC);
            g_cutscene_scene_manager->field_0248[j] = rec;
            rec[0] = r;
            rec[1] = g;
            rec[2] = b;
            rec[3] = a0;
            rec[4] = a1;
            rec[5] = a2;
            (*(u16 *)((u8 *)(rec) + (8))) = dur;
            (*(s16 *)((u8 *)(rec) + (0xA))) = 0;
            (*(s16 *)((u8 *)(rec) + (6))) = time;
        }
    }
}
