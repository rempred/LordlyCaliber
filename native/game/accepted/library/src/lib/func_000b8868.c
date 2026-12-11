#include "game/army_org_window_calls.h"
#include "game/army_org.h"

void func_000b8868(u8 *o) {
    s32 x = (*(s32 *)((u8 *)(o) + (0x24)));
    s32 y = (*(s32 *)((u8 *)(o) + (0x28)));
    s16 r = func_000b93d4(4, 0x12, D_801AA2B8, x - 12, y - 8, x - 4, y + 8, x - 0x3E, y - 0x10,
                                     x - 4, y + 0x10);
    u8 *st = g_army_org_workspace;
    st += r * 0x108;
    st[0x737] = o[0xE7];
}
