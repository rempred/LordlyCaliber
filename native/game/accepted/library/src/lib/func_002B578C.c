#include "game/cutscene_scene.h"

void func_002B578C(s32 i, s32 a, s32 b) {
    u8 *u = (u8 *)(&g_cutscene_scene_manager->scores)[i];
    if (b != -1) {
        (*(s32 *)((u8 *)(u) + (0x54))) = b;
    } else if (a != -1) {
        (*(s32 *)((u8 *)(u) + (0x50))) = a;
    }
}
