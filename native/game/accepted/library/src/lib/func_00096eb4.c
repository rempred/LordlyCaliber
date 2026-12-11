#include "game/army_org_menu_panel.h"

static inline void clip_menu_window(ArmyOrgWindow *window, s32 use_window_height)
{
    CombatDrawCommand *clip;
    u32 top_left, bottom_right;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    clip = g_display_list_cursor++;
    top_left = window->current[0] >= 0
        ? COMBAT_DRAW_FIELD((s32)(window->current[0] * 4.0f), 12, 12) | 0xED000000
        : 0xED000000;
    if (use_window_height) {
        u32 fields = top_left;
        if (window->current[1] >= 0) {
            fields |= COMBAT_DRAW_FIELD((s32)(window->current[1] * 4.0f), 0, 12);
        }
        clip->first = fields;
    } else {
        clip->first = top_left;
    }

    if (use_window_height) {
        u32 right = window->current[2] == 320
            ? 0x4FC000 : COMBAT_DRAW_FIELD((s32)(window->current[2] * 4.0f), 12, 12);
        if (window->current[3] != 240) {
            bottom_right = right | COMBAT_DRAW_FIELD((s32)(window->current[3] * 4.0f), 0, 12);
        } else {
            bottom_right = right | 0x3BC;
        }
        clip->second = bottom_right;
    } else {
        if (window->current[2] != 320) {
            bottom_right = COMBAT_DRAW_FIELD((s32)(window->current[2] * 4.0f), 12, 12) | 0x3BC;
        } else {
            bottom_right = 0x4FC3BC;
        }
        clip->second = bottom_right;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static inline void draw_menu_rows(ArmyOrgWindow *window, u8 page)
{
    s32 x, y, count, row, cursor;
    u8 list_index;
    PanelBorderAssets *assets;
    PanelMenuSelection *ranges;

    if (*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2) == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    assets = *(PanelBorderAssets **)(g_army_org_workspace + 0x1E24);
    ranges = (PanelMenuSelection *)(g_army_org_workspace + 0x1BE4);
    army_org_panel_set_alpha(*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2));
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    func_00087b30(D_06000180, (void *)((u32 *)g_army_org_workspace)[22], 80, 17, 2);
    list_index = (g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1;
    count = D_801939E9[list_index].last + 1;
    if (count > 5) {
        count = 5;
    }
    for (row = 0; row < count; row++) {
        func_00088304(x + 8, (row * 22 + y) + 44, ranges->first + row + 1, 1);
    }
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00087b30(assets->palette, assets->image, 16, 8, 6);
    func_0008c19c(x - 4, y + 28, window->current[2] + 4);
    func_00087b30(assets->palette + 0x20, assets->image + 0x40, 32, 16, 2);
    clip_menu_window(window, 0);
    func_00087200(x + 16, y - 3, 0x37);
    func_00087200(x + 64, y + 28, 0x20);
    if (g_army_org_workspace[0x9A] >= 3) {
        COMBAT_DRAW_PAIR(0xFA000000, 0x80808080);
    }
    clip_menu_window(window, 1);
    func_0008fa7c(assets, x + 8, y + 8, 92, ranges->cursor == -1);
    army_org_panel_set_alpha(*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + page * 2));
    if (ranges->cursor == -1 || g_army_org_workspace[0x9A] >= 3) {
        load_highlight_palette();
    }
    func_0004ef34(D_801EEE48, x + 14, y + 8);
    func_00050614();
    for (row = 0; row < count; row++) {
        func_0009046c(assets, ranges, 0, row, x + 20, (y + 40) + row * 22);
    }
    army_org_panel_reset_scissor();
    cursor = ranges->cursor;
    if (cursor >= 0) {
        draw_menu_cursor(x - 8, (cursor - ranges->first) * 22 + y + 40);
    } else {
        draw_menu_cursor(x - 8, y + 8);
    }
    func_0008bc4c(window, (PanelScrollRange *)ranges, 36, -12);
}

void func_00096eb4(s32 unused, s32 window_address, u8 page)
{
    draw_menu_rows((ArmyOrgWindow *)window_address, page);
}
