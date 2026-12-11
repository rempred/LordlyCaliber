#include "game/army_org_class_panel_draw.h"
#include "game/character_record.h"
#include "game/scenario_panel_rect.h"

static inline void clip_class_y(ArmyOrgWindow *window)
{
    CombatDrawCommand *p;
    u32 top, bottom;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    p = g_display_list_cursor++;
    top =
        window->current[1] >= 0 ? 0xED000000 | ((s32)(window->current[1] * 4.0f) & 0xFFF) : 0xED000000;
    p->first = top;
    bottom =
        window->current[3] != 240 ? 0x4FC000 | ((s32)(window->current[3] * 4.0f) & 0xFFF) : 0x4FC3BC;
    p->second = bottom;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
static inline void draw_class_values(s32 x, s32 y, s32 offset, s32 slot, u8 class_id)
{
    {
        u8 *state = g_army_org_workspace;
        CombatDrawCommand *cmd = g_display_list_cursor;

        cmd->first = 0xDE000000;
        cmd->second = (u32)D_060047F0;
        g_display_list_cursor = cmd + 1;
        func_00087b30(D_06000180, (u8 *)((u32 *)state)[0x58 / 4], 80, 17, 2);
    }
    func_00088304(x + 62, y + offset + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C2E / 2], 2);
    func_00087200(x + 78, y + offset + 44, 0x19);
    func_00088304(x + 109, y + offset + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C6E / 2], 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0008c474(class_id, x + 4, y + offset + 30);
}
static inline void draw_class_panel(ArmyOrgWindow *window, u8 page)
{

    u8 class_id;
    s32 alpha;
    s32 x, y;
    s32 slot, row;
    PanelScrollRange *range;
    s32 current_alpha = ((s16 *)((u8 *)window + 0xE0))[page];
    x = window->current[0];
    y = window->current[1];
    if (current_alpha == 0)
        return;
    alpha = (s16)current_alpha;
    range = (PanelScrollRange *)(g_army_org_workspace + 0x1BDA);
    clip_class_window(window, 3);
    army_org_panel_set_alpha(alpha);
    for (row = 0; row < 3; row++) {
        slot = row + range->first;
        if (slot > range->last)
            break;
        class_id = (g_army_org_workspace + 2 * slot)[0x1BEF];
        func_0004ef34((void *)g_class_records[class_id].name_ptr, x + 42, y + row * 34 + 28);
    }
    army_org_panel_set_alpha(alpha);
    load_panel_numbers();
    func_00087dec(ARMY_ORG_PANEL_ASSETS->palette + 0x5E0, ARMY_ORG_PANEL_ASSETS->image + 0x5128, 112,
                  14);
    {
        s32 visible = 0;
        for (row = 0; row < g_army_org_workspace[0x1DFF]; row++) {
            u8 tab = (g_army_org_workspace + row)[0x1E00];
            if (tab) {
                s32 left = (x + 4) + visible * 15;
                u32 shade = g_army_org_workspace[0x9D] == row ? 255 : 96;
                COMBAT_DRAW_PAIR(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) |
                                                 (u8)((s16 *)((u8 *)window + 0xE0))[page]);
                PANEL_RECT(left, y + 7, left + 14, y + 21,
                           ((g_army_org_workspace + row)[0x1E00] - 1) * 14, 0);
                visible++;
            }
        }
    }
    {
        CombatDrawCommand *p = g_display_list_cursor;
        u8 *state = g_army_org_workspace;
        p[0].first = 0xE7000000;
        p[0].second = 0;
        g_display_list_cursor = p + 1;
        p[1].first = 0xFA000000;
        p[1].second = 0xFFFFFF00 | alpha;
        g_display_list_cursor = p + 2;
        load_class_labels(state);
    }
    for (row = 0; row < 3; row++) {
        slot = row + range->first;
        if (slot > range->last)
            break;
        func_00087200(x + 42, y + row * 34 + 44, 0x28);
        func_00087200(x + 88, y + row * 34 + 44, 0x2A);
    }
    for (row = 0; row < 3; row++) {

        slot = row + range->first;
        if (slot > range->last)
            break;
        class_id = (g_army_org_workspace + 2 * slot)[0x1BEF];
        draw_class_values(x, y, row * 34, slot, class_id);
    }
    reset_class_scissor_and_load_labels();
    func_00087200(x + 4, y - 4, 0x22);
    clip_class_y(window);
    func_0008bc4c(window, range, 28, -12);
    draw_menu_cursor(x - 8, ((s16)range->field_00 - range->first) * 34 + y + 28);
    clip_class_window(window, 0);
}

void func_0009bc80(s32 unused, s32 address, u8 page)
{
    draw_class_panel((ArmyOrgWindow *)address, page);
}
