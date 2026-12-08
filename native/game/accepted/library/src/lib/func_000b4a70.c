#include "game/army_org.h"

void func_000b48f0(s32 a, s32 b, s32 c);
void func_000b4a70(s32 a) {
    u8 *st = g_army_org_workspace;
    s32 f;
    if (st[0x98] == 0 || st[0x99] == 1) {
        f = 1;
    } else {
        f = 0;
    }
    func_000b48f0(a, f, 1);
}
