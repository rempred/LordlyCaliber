/*
 * Draw the visible lines of an army menu's PanelLineList.
 * Show the continuation marker or scroll arrows and the message icon.
 */
#include "game/army_org_draw_calls.h"
#include "game/army_org_window_calls.h"
#include "game/army_org_panel_draw.h"

extern void func_0004ef34(void *text, s32 x, s32 y);
extern void army_org_draw_more_text_indicator(s32 x, s32 y);
extern u8 D_06004608[], D_06004690[], D_06004718[];

typedef struct {
    u8 reserved[0x500];
    void *lines[48];
    u8 mode, first, selected, visible, count, spacing;
} PanelLineList;


void func_00090E54(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = *(s16 *)((u8 *)window + page * 2 + 0xE0);
    s32 x, y, row;
    PanelLineList *list;

    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    list = window->data;
    for (row = 0; row < list->visible; row++) {
        if (list->first + row < list->count) {
            func_0004ef34(((PanelLineList *)window->data)->lines[list->first + row], x + 6, (y + 6) + row * list->spacing);
        }
    }
    switch (list->mode) {
    case 0:
        if (list->selected + list->visible < list->count) {
            army_org_draw_more_text_indicator(x + (window->current[2] - window->current[0]) - 20,
                          y + (window->current[3] - window->current[1]) - 20);
        }
        break;
    case 1:
        army_org_panel_reset_scissor();
        army_org_draw_text_scroll_arrows(window, list->first, list->selected);
        break;
    }

    if (!(window->id & 5)) {
        switch (*(u32 *)(g_army_org_workspace + 0x10C8) & 0xFFFF0000) {
        case 0x50000:
            army_org_panel_reset_scissor();
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004608);
            army_org_draw_panel_icon(x + 6, y - 9, 0x4A);
            break;
        case 0x40000:
        case 0x60000:
            army_org_panel_reset_scissor();
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004690);
            army_org_draw_panel_icon(x + 6, y - 9, 0x48);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            break;
        case 0x100000:
        case 0x110000:
        case 0x140000:
        case 0x150000:
        case 0x160000:
        case 0x180000:
            army_org_panel_reset_scissor();
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06004718);
            army_org_draw_panel_icon(x + 6, y - 9, 0x49);
            break;
        }
    }
}
