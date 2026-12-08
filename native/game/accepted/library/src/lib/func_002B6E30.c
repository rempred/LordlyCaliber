#include "game/loader_scene.h"
void *func_0002CD70(void *, int, unsigned int);
typedef unsigned char u8;
typedef signed short s16;
typedef signed int s32;
typedef unsigned int u32;
extern u8 *g_cutscene_scene_manager;
s32 func_002A13EC(s32 a, s32 b, s32 c, s32 d);
void bzero(void *p, s32 n);
void func_002B6E30(u8 i, s32 a, s32 b, s32 c) {
    u8 *u = ((u8 **)(g_cutscene_scene_manager + 0x1AC0))[i];
    (*(s32 *)((u8 *)(u) + (0x2C))) = i;
    if (a != -1) {
        (*(s32 *)((u8 *)(u) + (0x30))) = a;
    }
    if (b != -1) {
        (*(s16 *)((u8 *)(u) + (0x44))) = b;
    }
    (*(s16 *)((u8 *)(u) + (0x42))) = func_002A13EC((*(s32 *)((u8 *)(u) + (0x30))), (*(s16 *)((u8 *)(u) + (0x44))), 0, 0);
    u[0x4C] = c;
    (*(s32 *)((u8 *)(u) + (0x38))) = 0;
    (*(s32 *)((u8 *)(u) + (0x3C))) = 0;
    (*(s32 *)((u8 *)(u) + (0x34))) = -1;
    func_0002CD70(u, 0xFF, 0x10);
    bzero(u + 0x10, 0x10);
    D_8022EFB0(u);
}
