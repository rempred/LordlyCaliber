#include "game/ovl06_scene_calls.h"

void func_000FE290(void *arg0, float x, float y) {
    (*(signed short *)((signed char *)(arg0) + (0x16))) = 4;
    (*(signed short *)((signed char *)(arg0) + (0x14))) = 0xFF;
    (*(signed short *)((signed char *)(arg0) + (0x12))) = 0xFF;
    (*(signed short *)((signed char *)(arg0) + (0xC))) = 0xFF;
    (*(signed short *)((signed char *)(arg0) + (0x18))) = 0;
    (*(signed short *)((signed char *)(arg0) + (0x10))) = 0;
    (*(signed short *)((signed char *)(arg0) + (0xE))) = 0;
    *(float *)((unsigned char *)arg0 + 4) = x;
    *(float *)((unsigned char *)arg0 + 8) = y;
    (*(signed short *)((signed char *)(arg0) + (0))) = 1;
}
