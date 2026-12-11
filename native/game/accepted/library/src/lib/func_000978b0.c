#include "game/army_org_menu_panel.h"
#include "game/scenario_panel_rect.h"

extern u8 D_801EEE58[];
void func_00087dec(void *palette, void *image, u16 width, u16 height);

static inline void draw_menu_rows(ArmyOrgWindow *window, u8 page)
{
    s32 x, y, count, row, cursor;
    s32 visible_tab_count;
    u8 list_index;
    PanelBorderAssets *assets;
    PanelMenuSelection *ranges;

    if (*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2) == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    assets = *(PanelBorderAssets **)(g_army_org_workspace + 0x1E24);
    ranges = (PanelMenuSelection *)(g_army_org_workspace + 0x1BDA);
    army_org_panel_set_alpha(*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2));
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    func_00087b30(D_06000180, (void *)((u32 *)g_army_org_workspace)[22], 80, 17, 2);
    list_index = g_army_org_workspace[0x9D];
    count = D_80193A51[list_index].last + 1;
    if (count > 3) {
        count = 3;
    }
    for (row = 0; row < count; row++) {
        func_00088304(x + 8, (row * 22 + y) + 86, ranges->first + row + 1, 1);
    }

    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    if (g_army_org_workspace[0x9A] >= 3) {
        COMBAT_DRAW_PAIR(0xFA000000, 0x80808080);
    }
    func_0008fa7c(assets, x + 8, y + 24, 92, ranges->cursor == -2);
    func_0008fa7c(assets, x + 8, y + 46, 92, ranges->cursor == -1);
    army_org_panel_set_alpha(*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2));
    func_00087dec(assets->palette + 0xE0, assets->image + 0x440, 48, 16);
    for (row = 0, visible_tab_count = 0; row < 3; row++) {
        if ((g_army_org_workspace + row)[0x1E00] != 0) {
            s32 left = (x + 4) + (visible_tab_count * 15);
            s32 right = left + 14;
            u32 intensity = g_army_org_workspace[0x9D] == row ? 0xFF : 0x60;
            COMBAT_DRAW_PAIR(0xFA000000, (intensity << 24) | (intensity << 16) |
                             (intensity << 8) | (u8)*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2));
            PANEL_RECT(left, y + 5, right, y + 19, row * 13, 0);
            visible_tab_count++;
        }
    }
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2));
    if (ranges->cursor == -2 || g_army_org_workspace[0x9A] >= 3) {
        load_highlight_palette();
    }
    func_0004ef34(D_801EEE48, x + 14, y + 24);
    func_00050614();
    if (ranges->cursor == -1 || g_army_org_workspace[0x9A] >= 3) {
        load_highlight_palette();
    }
    func_0004ef34(D_801EEE58, x + 10, y + 46);
    func_00050614();
    for (row = 0; row < count; row++) {
        func_0009046c(assets, ranges, 1, row, x + 20, (y + 82) + row * 22);
    }
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    cursor = ranges->cursor;
    if (cursor >= 0) {
        draw_menu_cursor(x - 8, (cursor - ranges->first) * 22 + y + 82);
    } else {
        draw_menu_cursor(x - 8, cursor * 22 + y + 68);
    }
    func_00087b30(assets->palette, assets->image, 16, 8, 6);
    func_0008c19c(x - 4, y + 68, window->current[2] + 4);
    func_00087b30(assets->palette + 0x20, assets->image + 0x40, 32, 16, 2);
    func_00087200(x + 16, y - 3, 0x37);
    func_00087200(x + 64, y + 68, 0x20);
    func_0008bc4c(window, (PanelScrollRange *)ranges, 80, -12);
}
void func_000978b0(s32 unused, s32 window_address, u8 page)
{
    draw_menu_rows((ArmyOrgWindow *)window_address, page);
}
