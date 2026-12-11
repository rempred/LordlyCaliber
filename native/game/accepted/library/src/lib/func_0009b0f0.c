#include "game/army_org_class_panel_draw.h"
#include "game/character_record.h"
#include "game/scenario_panel_rect.h"

static inline void draw_selected_counts(s32 x, s32 y, s32 row, s32 slot, u8 class_id)
{
    func_00088304(x + 62, (y + row * 34) + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C2E / 2], 2);
    func_00087200(x + 78, (y + row * 34) + 44, 0x19);
    func_00088304(x + 109, (y + row * 34) + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C6E / 2], 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_0008c474(class_id, x + 4, (y + row * 34) + 30);
}
static inline void draw_class_panel(ArmyOrgWindow *window, u8 page)
{
    s32 alpha;
    s32 x, y;
    s32 slot, row;
    s32 pending;
    u8 class_id;
    PanelScrollRange *range;
    s32 current_alpha = ((s16 *)((u8 *)window + 0xE0))[page];
    x = window->current[0];
    y = window->current[1];
    if (current_alpha == 0)
        return;
    alpha = (s16)current_alpha;
    range = (PanelScrollRange *)(g_army_org_workspace + 0x1BE4);
    pending = window->pending != 0;
    army_org_panel_set_alpha(pending ? 255 : alpha);
    load_panel_numbers();
    func_00087dec(ARMY_ORG_PANEL_ASSETS->palette + 0x5E0, ARMY_ORG_PANEL_ASSETS->image + 0x5128, 112,
                  14);
    {
        s32 visible = 0;
        u8 *state = g_army_org_workspace;
        row = 0;
        if (g_army_org_workspace[0x1DFF]) {
            do {
                u8 tab = (state + row)[0x1E00];
                if (tab) {
                    s32 left = (x + 4) + visible * 15;
                    u32 shade = state[0x9D] == row ? 255 : 96;
                    COMBAT_DRAW_PAIR(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) |
                                                     (u8)((s16 *)((u8 *)window + 0xE0))[page]);
                    PANEL_RECT(left, y + 7, left + 14, y + 21, ((state + row)[0x1E00] - 1) * 14, 0);
                    visible++;
                }
                state = g_army_org_workspace;
                row++;
            } while (row < (s32)state[0x1DFF]);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_panel_set_alpha(alpha);
    slot = (s16)range->field_00;
    class_id = (g_army_org_workspace + slot * 2)[0x1BEF];
    func_0004ef34((void *)g_class_records[class_id].name_ptr, x + 42, y + 28);
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        u8 *state = g_army_org_workspace;
        cmd->first = 0xFA000000;
        cmd->second = 0xFFFFFF00 | alpha;
        g_display_list_cursor = cmd + 1;
        load_class_labels(state);
    }
    /* The selected class occupies the first display row. */
    row = 0;
    army_org_panel_set_alpha(pending && slot == (s16)range->field_00 ? 255 : alpha);
    func_00087200(x + 42, (y + row * 34) + 44, 0x28);
    func_00087200(x + 88, (y + row * 34) + 44, 0x2A);
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        u8 *state = g_army_org_workspace;

        cmd->first = 0xDE000000;
        cmd->second = (u32)D_060047F0;
        g_display_list_cursor = cmd + 1;
        func_00087b30(D_06000180, (u8 *)((u32 *)state)[0x58 / 4], 80, 17, 2);
    }
    army_org_panel_set_alpha(pending && slot == (s16)range->field_00 ? 255 : alpha);
    draw_selected_counts(x, y, row, slot, class_id);
    army_org_panel_set_alpha(alpha);
    reset_class_scissor_and_load_labels();
    func_00087200(x + 4, y - 4, 0x22);
    clip_class_window(window, 0);
}

void func_0009b0f0(s32 unused, s32 address, u8 page)
{
    draw_class_panel((ArmyOrgWindow *)address, page);
}
