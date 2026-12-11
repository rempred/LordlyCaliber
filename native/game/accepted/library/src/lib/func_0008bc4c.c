#include "game/army_org_draw_calls.h"
#include "game/army_org_window.h"
#include "game/scenario_panel_rect.h"

extern u8 D_06004C10[], D_06004BF0[];

typedef struct {
    u16 field_00;
    u16 first;
    u16 visible;
    u16 last;
} PanelScrollRange;

void func_0008bc4c(ArmyOrgWindow *window, PanelScrollRange *range, s32 top_offset, s32 bottom_offset)
{
    s32 x = window->current[2] - 4;
    s32 top = window->current[1] + top_offset;
    s32 bottom = window->current[3] + bottom_offset;
    s32 track_top = top + 10;
    s32 track_end = bottom - 2;
    float height = track_end - track_top;
    float first = range->first;
    float last = range->last;
    float visible = range->visible - 1;
    s32 thumb_top;
    s32 thumb_bottom;

    if (last == 0.0f) {
        thumb_top = track_top;
        thumb_bottom = (s32)(thumb_top + height + 0.5f);
    } else {
        thumb_top = (s32)(track_top + (first / last) * height + 0.5f);
        thumb_bottom = (s32)(thumb_top + (visible / last) * height + 0.5f);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004C10);
    if (range->first != 0) {
        func_00087200(x, top, 0x51);
    }
    if (range->last >= range->first + range->visible) {
        func_00087200(x, bottom, 0x52);
    }
    if (range->first != 0 || range->first + range->visible <= range->last) {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_06004BF0);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        PANEL_RECT(x - 1, thumb_top, x + 6, thumb_bottom - 1, 0, 8);
        PANEL_RECT(x - 1, thumb_bottom - 2, x + 6, thumb_bottom, 8, 8);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
