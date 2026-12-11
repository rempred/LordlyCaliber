#include "game/army_org_draw_calls.h"
#include "game/army_org_window_calls.h"
#include "game/army_org_panel_draw.h"

extern void func_0004ef34(void *text, s32 x, s32 y);
extern u8 D_801EEE24[], D_801EEE2C[], D_801EEE38[];
extern u8 D_060059E8[];

void func_00096b74(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = *(s16 *)((u8 *)window + page * sizeof(s16) + 0xE0);
    s32 x = window->current[0];
    s32 y = window->current[1];

    if (alpha == 0) {
        return;
    }
    army_org_panel_set_alpha(alpha);
    func_0004ef34(D_801EEE24, x + 21, y + 2);
    func_0004ef34(D_801EEE2C, x + 21, y + 18);
    func_0004ef34(D_801EEE38, x + 21, y + 34);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060059E8);
    {
        s32 row_offset = window->field_E7 * 16;
        s32 cursor_y = y + 4;
        func_00087200(x + 3, row_offset + cursor_y, 0x46);
    }
}
