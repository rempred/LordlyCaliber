#include "game/army_org_legion_projection.h"

typedef float f32;
extern s16 D_801EE38C[][2];

void func_000b43a4(f32 *x, f32 *y, s32 i, s32 slot_index) {
    s16 *off;
    func_000b4428(x, y, i, slot_index);
    off = D_801EE38C[*(u16 *)(g_army_org_workspace + 0x19A)];
    *x -= off[0];
    *y -= off[1];
}
