#include "game/army_org.h"

void func_000ad6a0(void) {
    u8 *s = g_army_org_workspace;
    s32 i;
    (*(s16 *)((u8 *)(s) + (0x1BCC))) = 0;
    (*(s32 *)((u8 *)(s) + (0x1BD0))) = -1;
    for (i = 0; i < 3; i++) {
        (*(s32 *)((u8 *)(s + i * 0x5C) + (0x1B08))) = -1;
        (*(s32 *)((u8 *)(s + i * 0x5C) + (0x1B0C))) = 0;
    }
}
