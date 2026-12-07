#include "game/ovl06_scene_calls.h"

void func_000FDC4C(void *arg0, void *image, float x, float y, s16 alpha) {
    *(void **)((unsigned char *)arg0 + 0xC) = image;
    *(float *)((unsigned char *)arg0 + 4) = x;
    *(float *)((unsigned char *)arg0 + 8) = y;
    (*(signed short *)((signed char *)(arg0) + (0x16))) = 0;
    (*(signed short *)((signed char *)(arg0) + (0x14))) = 0;
    (*(signed short *)((signed char *)(arg0) + (0x12))) = 0;
    (*(signed short *)((signed char *)(arg0) + (0))) = 1;
    (*(unsigned short *)((signed char *)(arg0) + (0x18))) = alpha;
    (*(unsigned short *)((signed char *)(arg0) + (0x10))) = alpha;
}
