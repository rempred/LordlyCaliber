#include "game/ovl06_scene_calls.h"

s32 rand(void);
void func_000FDE88(u8 *p, float x, float y) {
    s32 pad[4];
    (*(s16 *)((u8 *)(p) + (0x14))) = 0xFF;
    (*(s16 *)((u8 *)(p) + (0x12))) = 0xFF;
    (*(s16 *)((u8 *)(p) + (0xC))) = 0xFF;
    (*(u16 *)((u8 *)(p) + (0))) = 1;
    *(float *)(p + 4) = x;
    *(float *)(p + 8) = y;
    (*(s16 *)((u8 *)(p) + (0x10))) = 0;
    (*(s16 *)((u8 *)(p) + (0xE))) = 0;
    (*(s16 *)((u8 *)(p) + (0x18))) = 10;
    rand();
    rand();
    (*(s16 *)((u8 *)(p) + (0x16))) = rand() & 0xF;
    (*(s16 *)((u8 *)(p) + (0x1A))) = 0;
}
