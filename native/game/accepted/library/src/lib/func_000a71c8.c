#include "game/army_org.h"

typedef float f32;
s32 func_000a71c8(f32 x) {
    f32 d = (*(f32 *)((u8 *)(g_army_org_workspace) + (0x5F8))) - x - 10.0f;
    return ((180.0f < d) | (d < -160.0f)) ^ 1;
}
