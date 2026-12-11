#include "game/army_org_window_calls.h"
void D_801B3B00(s32 unused, s32 window_address, u8 page);
void func_000b4700(s16 *a, s16 *b, s16 *c, s16 *d);
void func_000b8a94(void) {
    s16 a, b, c, d;
    func_000b4700(&a, &b, &c, &d);
    func_000b94b0(0, 10, D_801B3B00, a, b, c, d);
}
