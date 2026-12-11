#include "game/cutscene_scene.h"

typedef float f32;
void func_0029C5A0(s32 i, s32 v) {
    s32 end;
    u8 *u;
    if (i == -1) {
        i = 0;
        end = 28;
    } else {
        end = i + 1;
    }
    for (; i < end; i++) {
        u = (u8 *)g_cutscene_scene_manager->actors[i];
        if (u != ((void *)0)) {
            if (v != -1) {
                (*(f32 *)((u8 *)(u) + (0x120))) = v;
            }
            (*(s32 *)((u8 *)(u) + (0x128))) = 0;
            u[0x145] = (u[0x145] & ~1) | 4;
        }
    }
}
