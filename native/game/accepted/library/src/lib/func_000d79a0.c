#include "game/army_org_window_calls.h"
#include "game/army_org.h"

u8 *D_801CC410(s32 id);
void D_801CC4A0(u8 *w);
void func_0009181c(s32 unused, s32 window_address, u8 page);
void func_000983ac(s32 unused, s32 window_address, u8 page);
void func_000d79a0(u16 squad) {
    s16 k;
    s32 o;
    func_000b93d4(0x800, 10, func_0009181c, 0x1A, 0x14, 0x8A, 0x1C, 0x1A, 0x14, 0x8A, 0x80);
    k = func_000b93d4(0x400, 10, func_000983ac, 0x94, 0x14, 0x12C, 0x1C, 0x94, 0x14, 0x12C, 0x80);
    D_801CC4A0(D_801CC410(0));
    o = k * 0x108 + 0x650;
    (g_army_org_workspace + o)[0xE7] = 2;
}
