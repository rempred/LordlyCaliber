#include "game/army_org_panel_draw.h"
#include "game/battle_clash.h"
#include "game/scenario_panel_rect.h"

extern u8 D_060047F0[], D_06000180[];
u8 func_000bbad0(void);

void func_0009db5c(s32 unused, s32 window_address, u8 layer)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s32 x, y, show_legions, index;

    if (*(s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + layer * 2) == 0) {
        return;
    }
    show_legions = func_000bbad0() != 0;
    x = window->current[0];
    y = window->current[1];
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    func_00087b30(D_06000180, (void *)((u32 *)g_army_org_workspace)[22], 80, 17, 2);
    func_00088304(x + 32, y + 14, g_player_soldier_pool.total_count, 3);
    func_00088304(x + 100, y + 14, ARMY_ORG_WORKSPACE->member_count - 1, 2);
    func_00088304(x + 168, y + 14, ARMY_ORG_WORKSPACE->squad_count, 2);
    if (show_legions) {
        func_00088304(x + 236, y + 14, ARMY_ORG_WORKSPACE->legion_count, 1);
    }

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x560, ARMY_ORG_PANEL_ASSETS->image + 0x44F8, 48, 16, 2);
    func_00087200(x + 12, y + 8, 0x73);
    func_00087200(x + 144, y + 8, 0x74);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x580, ARMY_ORG_PANEL_ASSETS->image + 0x4678, 32, 16, 2);
    func_00087200(x + 80, y + 8, 0x75);
    if (show_legions) {
        func_00087200(x + 216, y + 8, 0x76);
    }
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x540, ARMY_ORG_PANEL_ASSETS->image + 0x40F8, 64, 32, 2);
    {
        CombatDrawCommand *command;
        s32 left, right;
        u32 lower, upper;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        command = g_display_list_cursor++;
        left = window->current[0];
        upper = left < 0 ? 0xED000000 : (0xED000000 | (((u32)(s32)((float)left * 4.0f) & 0xFFF) << 12));
        command->first = upper;
        right = window->current[2];
        lower = right == 320 ? 0x4FC3BC : (((u32)(s32)((float)right * 4.0f) & 0xFFF) << 12) | 0x3BC;
        command->second = lower;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00087200(x + 13, y - 6, 0x6E);
    func_00087200(x + 73, y - 6, 0x6F);
    func_00087200(x + 156, y - 6, 0x70);
    if (show_legions) {
        func_00087200(x + 219, y - 6, 0x72);
    }
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x840, ARMY_ORG_PANEL_ASSETS->image + 0x5AC8, 16, 8, 11);
    for (index = 1; (show_legions ? index < 4 : index < 3); index++) {
        s32 right = x + index * 68;
        PANEL_RECT(right - 4u, window->current[1], right, window->current[3], 0, 0);
    }
}

