#include "game/army_org_window_calls.h"
#include "game/army_org.h"
#include "game/menu_cursor_stack.h"

void func_000912f4(s32 index, s32 window_address, u8 layer);
void func_000ad1f8(s32 window, s32 value);
extern u8 D_800E9C10;

void func_000b48f0(s32 value, s32 placement, s32 check)
{
    s32 kind = value & 0xFFFF0000;
    s32 height;
    ArmyOrgWindowCallback callback;
    s32 top;
    s32 bottom;
    s16 target_top;
    s16 target_bottom;
    s32 window;

    if (((kind == 0x1C0000) | (kind == 0x1D0000)) || kind == 0x1E0000) {
        callback = func_000912f4;
        height = 56;
    } else {
        callback = func_00090E54;
        height = 40;
    }
    if ((u8)check && ((D_800E9C10 == 0) & (kind == 0x50000))) {
        return;
    }
    *(s32 *)(g_army_org_workspace + 0x10C8) = value;
    if ((u8)placement == 1) {
        top = 203;
        bottom = 207;
        target_top = 207 - height;
        target_bottom = 207;
    } else if ((u8)placement == 2) {
        top = 118;
        bottom = 122;
        target_top = 120 - height / 2;
        target_bottom = 120 + height / 2;
    } else {
        top = 24;
        bottom = 28;
        target_top = 24;
        target_bottom = 24 + height;
    }
    window = func_000b93d4(0x100, 18, callback, 156, top, 164, bottom,
                           24, target_top, 296, target_bottom);
    *(s32 *)(g_army_org_workspace + 0x10CC) = window;
    func_000ad1f8(window, *(s32 *)(g_army_org_workspace + 0x10C8));
    func_000ae30c(11, 0, 0);
}
