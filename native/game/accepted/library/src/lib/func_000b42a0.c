#include "game/army_org.h"

typedef float f32;
extern s16 D_801EE38C[][2];

void func_000b42a0(f32 *x, f32 *y, s32 n) {
    s16 *ofs = D_801EE38C[*(u16 *)(g_army_org_workspace + 0x19A)];
    s32 ci = (ARMY_ORG_WORKSPACE->independent_squads - 1) / 3 - n / 3;
    s32 ri = 2 - n % 3;
    f32 c = ci;
    f32 r = ri;
    *x = c * 72.0f + r * 30.0f - ofs[0] + 0.5f;
    *y = r * 50.0f - c * 20.0f - ofs[1] + 0.5f;
}
