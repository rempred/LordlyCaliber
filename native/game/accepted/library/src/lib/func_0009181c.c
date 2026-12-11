#include "game/army_org_menu_panel.h"
#include "game/army_org_selection_list.h"
#include "game/character_record.h"
#include "game/equipment_data.h"

extern u8 D_801EE868[];

static inline ArmyOrgWorkspace *selected_squad_origin(void)
{
    s32 slot = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
    return (ArmyOrgWorkspace *)(g_army_org_workspace + sizeof(ArmyOrgSquad) * slot);
}

typedef struct {
    u8 reserved[0x1C];
    u32 bank;
} ItemPanelAssets;

static inline void draw_item_tile(u16 tile, s32 top, s32 x, u8 *state)
{
    u32 image_offset = tile * 256 + 512;

    COMBAT_DRAW_PAIR(0xFD500000, (u32)((const ItemPanelAssets *)state)->bank + image_offset);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    func_00087200(x + 4, top, 0x1B);
}

static inline void draw_item_at(s32 top, s32 item, s32 x, u8 *state)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    draw_item_tile((u16)(item - 1), top, x, state);
}

static inline void draw_squad_item_icon(s32 item, s32 y, s32 row, s32 x)
{
    u8 *state;

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    state = g_army_org_workspace;
    {
        u32 bank = ((const ItemPanelAssets *)state)->bank;
        COMBAT_DRAW_PAIR(0xFD100000, bank);
    }
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    draw_item_at(row * 16 + y + 24, item, x, state);
}

void func_0009181c(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s32 x = window->current[0];
    s32 y = window->current[1];
    s16 alpha = ((s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)))[page];
    PanelScrollRange *range = (PanelScrollRange *)(g_army_org_workspace + 0x1BE4);
    s32 count, row;
    u32 squad_slot;
    u8 *state;

    if (alpha == 0) {
        return;
    }

    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        state = g_army_org_workspace;
        cmd->first = 0xFC119623;
        cmd->second = 0xFF2FFFFF;
        squad_slot = ((ArmyOrgSelection *)state)->squad;
        g_display_list_cursor = cmd + 1;
    }

    if (squad_slot < 128) {
        ArmyOrgSquad *squad = (ArmyOrgSquad *)(state + sizeof(ArmyOrgSquad) * squad_slot + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads));
        func_0004ef34(&g_player_character_records[squad->members[squad->leader]], x + 4, y + 6);
        count = selected_squad_origin()->squads[0].item_count;
        for (row = 0; (count < 5 ? row < count : row < 5); row++) {
            s32 slot = row + range->first;
            s32 item = selected_squad_origin()->squads[0].items[slot];

            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
            func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0,
                          ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
            func_00087200(x + 4, y + row * 16 + 24, 0x13);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            if ((s16)range->field_00 == slot && g_army_org_workspace[0x9A] == 1) {
                func_00088fe0(x, y + row * 16 + 24, window->current[2], y + row * 16 + 40,
                              ((s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)))[page]);
                if (item) {
                    load_highlight_palette();
                    func_0004ef34(item_get_name(item), x + 20, y + row * 16 + 25);
                    func_00050614();
                }
            } else if (item) {
                func_0004ef34(item_get_name(item), x + 20, y + row * 16 + 25);
            }
            if (item) {
                draw_squad_item_icon(item, y, row, x);
            }
        }
    }
    army_org_panel_reset_scissor();
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x4E0, ARMY_ORG_PANEL_ASSETS->image + 0x3C48, 32, 8, 2);
    func_00087200(x + 42, y - 3, 0x2D);
    {
        u16 tail_slot;
        CombatDrawCommand *cmd;
        u8 *panel;
        cmd = g_display_list_cursor;
        cmd->first = 0xE7000000;
        panel = g_army_org_workspace;
        cmd->second = 0;
        tail_slot = ((ArmyOrgSelection *)panel)->squad;
        g_display_list_cursor = cmd + 1;
        if (tail_slot < 128) {
            func_0008bc4c(window, range, 24, -12);
            if (g_army_org_workspace[0x9A]) {
                draw_menu_cursor(x - 8, ((s16)range->field_00 - range->first) * 16 + y + 26);
            }
        }
    }
}
