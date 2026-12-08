#include "game/army_org.h"

typedef float f32;

void func_000b362c(f32 *x, f32 *y, s32 n) {
    s32 col = (ARMY_ORG_WORKSPACE->independent_squads - 1) / 3 - n / 3 + 1;
    s32 row = 2 - n % 3;
    f32 c = col;
    f32 r = row;
    *x = c * 72.0f + r * 30.0f + 0.5f;
    *y = r * 50.0f - c * 20.0f + 0.5f - 72.0f;
}
