#include "game/army_org_menu_panel.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"

extern u8 D_060047A0[], D_801EE868[];
void *D_8016B070(u8 strategy);

void func_0009e580(s32 unused, s32 window_address, u8 layer)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    ArmyOrgSquad *squad;
    ArmyOrgListCursor *selected;
    s32 x, y, index;
    u8 squad_number;
    s32 cursor_row;
    s16 alpha;
    u8 *workspace;

    alpha = *(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + layer * 2);
    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);

    workspace = g_army_org_workspace;
    selected = (ArmyOrgListCursor *)(workspace + 0x1BDA);
    squad_number = (u8)((ArmyOrgSelection *)workspace)->squad;
    if (squad_number < 0x80) {
        squad = &((ArmyOrgWorkspace *)workspace)->squads[squad_number];
        for (index = 0; index < 4; index++) {
            s32 text_y, selected_row;
            s32 row_y = index * 16 + y;
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            selected_row = selected->position;
            if (selected_row == index) {
                func_00088fe0(x, row_y + 4, window->current[2], row_y + 20, *(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + layer * 2));
                func_00050604();
                {
                    CombatDrawCommand *load = g_display_list_cursor;
                    u8 *palette = D_06000080;
                    g_display_list_cursor = load + 1;
                    load[0].first = 0xFD100000;
                    load[0].second = (u32)palette;
                    g_display_list_cursor = load + 2;
                    load[1].first = 0xE8000000;
                    load[1].second = 0;
                    g_display_list_cursor = load + 3;
                    load[2].first = 0xF5000100;
                    load[2].second = 0x07000000;
                    g_display_list_cursor = load + 4;
                    load[3].first = 0xE6000000;
                    load[3].second = 0;
                    g_display_list_cursor = load + 5;
                    load[4].first = 0xF0000000;
                    load[4].second = 0x0703C000;
                    g_display_list_cursor = load + 6;
                    load[5].first = 0xE7000000;
                    load[5].second = 0;
                }
            }
            text_y = (y + 5) + index * 16;
            func_0004ef34(D_8016B070((u8)index), x + 20, text_y);
            func_00050614();
            if (index == squad->field_1E) {
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
                func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x440, ARMY_ORG_PANEL_ASSETS->image + 0x39C8, 64, 16, 2);
                func_00087200(x + 4, text_y, 0x18);
            }
        }
    } else {
        func_0008acf0(x + 4, y + 16, *(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + layer * 2), 1);
    }

    army_org_panel_reset_scissor();
    cursor_row = selected->position;
    draw_menu_cursor(x - 8, (cursor_row * 16 + y) + 4);
}
