#include "game/cutscene_scene.h"

inline void func_002A8EDC(u8 a, u8 b) {
    CutsceneSceneManager *ctx = g_cutscene_scene_manager;
    u8 *pa = (u8 *)ctx->actors[a];
    u8 *pb = (u8 *)ctx->actors[b];
    ctx->actors[a] = pb;
    ctx->actors[b] = pa;
    if (pa != ((void *)0)) {
        (*(s32 *)((u8 *)(pa) + (0xE4))) = b;
    }
    if (pb != ((void *)0)) {
        (*(s32 *)((u8 *)(pb) + (0xE4))) = a;
    }
}
