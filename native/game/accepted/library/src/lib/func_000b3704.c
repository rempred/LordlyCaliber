#include "game/army_org.h"

typedef float f32;
extern s16 D_801EE38C[][2];

void func_000b3704(f32 *x, f32 *y, s32 i) {
    s32 c = (ARMY_ORG_WORKSPACE->independent_squads - 1) / 3 - i / 3 + 1;
    s32 r = 2 - i % 3;
    f32 col = c;
    f32 row = r;
    s16 *o = D_801EE38C[*(u16 *)(g_army_org_workspace + 0x19A)];
    *x = col * 72.0f + row * 30.0f + 0.5f;
    *y = row * 50.0f - col * 20.0f + 0.5f - 72.0f;
    *x = *x - o[0] + 0.5f;
    *y = *y - o[1] + 0.5f;
}
