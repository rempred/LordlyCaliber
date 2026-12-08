#include "game/army_org.h"

extern s16 D_801EE38C[][2];
void func_000aa2ec(u8 k, s32 x, s32 y);

void func_000aaf74(s32 k, s32 x, s32 y) {
    s16 *p;
    s32 j = 0;
    s32 i = 0;
    s32 o = k * sizeof(ArmyOrgSquad);
    s32 none = 0xFF;
    for (p = D_801EE38C[0]; i < 9; i++, p += 2) {
        if (((ArmyOrgWorkspace *)(g_army_org_workspace + o + i))->squads[0].members[0] != none) {
            func_000aa2ec(j, x + p[0] + 12, y + p[1] - 32);
            j += 2;
        }
    }
}
