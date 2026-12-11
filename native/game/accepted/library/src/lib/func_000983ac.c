#include "game/army_org_menu_panel.h"
#include "game/equipment_data.h"
#include "game/scenario_item_views.h"

extern u8 D_060001A0[], D_06003FE8[], D_06005E30[], D_801EE868[];
extern u16 D_801EE388[];

static inline void select_item_palette(u32 palette, u32 count, u32 tile_mode)
{
    COMBAT_DRAW_PAIR(0xFD100000, palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(tile_mode, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, count);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

typedef struct {
    u8 prefix[0x1C];
    u32 icon_bank;
} StockImages;

static inline void finish_stock_icon(u16 tile, s32 top, s32 left, u8 *state)
{
    u32 offset = tile * 256 + 512;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, ((StockImages *)state)->icon_bank + offset);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    func_00087200(left, top, 0x1B);
}

static inline void draw_stock_tile(s32 top, s32 item, s32 x, u8 *state)
{
    finish_stock_icon((u16)(item - 1), top, x + 4, state);
}

static inline s32 stock_cursor_offset(u8 step)
{
    ArmyOrgCursorOffsets pattern = D_801EF8E8;
    s32 offset;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060059E8);
    if (step) {
        u8 *state = g_army_org_workspace;
        u8 frame = state[0x60B];
        offset = pattern.offsets[frame];
        if (step == 1) {
            state[0x60B] = frame + 1;
        }
        if (offset == 99) {
            offset = 0;
            g_army_org_workspace[0x60B] = 0;
        }
    } else {
        offset = 0;
    }
    return offset;
}

static inline void draw_stock_name(s32 item, s32 x, s32 y, s32 row)
{
    s8 *name;
    s32 label_offset = 7;
    label_offset += row * 16;
    name = item_get_name(item);
    func_0004ef34(name, x + 20, y + label_offset);
}

static inline void load_stock_highlight(void)
{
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

void func_000983ac(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = ((s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)))[page];
    PanelScrollRange *range;
    s32 x, y = window->current[1], row, slot, cursor_y, cursor_x;
    u8 step;
    s32 offset;
    u16 palette_offset;
    u32 tile_mode, count_mode;
    if (alpha == 0) {
        return;
    }
    army_org_panel_set_alpha(alpha);
    range = (PanelScrollRange *)(g_army_org_workspace + 0x1BDA);
    for (row = 0; row < 6; row++) {
        u32 index;
        s32 top = row * 16 + y;
        x = window->current[0];
        slot = row + range->first;
        index = ((u16 *)(g_army_org_workspace + 0x1BEE))[slot];
        if (slot == (s16)range->field_00 && g_army_org_workspace[0x9A]) {
            x += 4;
        }
        if (slot < range->last) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
            func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0, ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16,
                          16, 2);
            func_00087200(x + 4, top + 6, 0x13);
        }
        if (slot == range->last) {
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06005E30);
            func_00087200(x + 4, top + 6, 0x13);
        } else if (slot < range->last) {
            index = (u32)g_item_inventory[(u16)index].field00;
            if ((s16)range->field_00 == slot) {
                func_00088fe0(window->current[0], top + 6, window->current[2], top + 22,
                              ((s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)))[page]);
                if (index != 0xFF) {
                    load_stock_highlight();
                    draw_stock_name(index, x, y, row);
                    func_00050614();
                }
            } else if (index != 0xFF) {
                draw_stock_name(index, x, y, row);
            }
            if (index != 0xFF) {
                u8 *state;
                u32 bank;
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                state = g_army_org_workspace;
                bank = ((StockImages *)state)->icon_bank;
                COMBAT_DRAW_PAIR(0xFD100000, bank);
                COMBAT_DRAW_PAIR(0xE8000000, 0);
                COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
                draw_stock_tile((row * 16 + y) + 6, index, x, state);
            }
        }
    }
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        u8 *state = g_army_org_workspace;

        cmd->first = 0xDE000000;
        cmd->second = (u32)D_060047F0;
        g_display_list_cursor = cmd + 1;
        func_00087b30(D_06000180, (u8 *)((u32 *)state)[0x58 / 4], 80, 17, 2);
    }
    row = 0;
    tile_mode = 0xF5000100;
    count_mode = 0x0703C000;
    for (; row < 6; row++) {
        s32 index;

        slot = row + range->first;
        x = window->current[0];
        if (slot == (s16)range->field_00 && g_army_org_workspace[0x9A]) {
            x += 4;
        }
        index = ((u16 *)(g_army_org_workspace + 0x1BEE))[slot];
        if ((s16)range->field_00 == slot) {
            select_item_palette((u32)D_060001A0, count_mode, tile_mode);
        } else {
            select_item_palette((u32)D_06000180, count_mode, tile_mode);
        }
        if (slot < range->last) {
            s32 top = (row * 16 + y) + 11;
            func_00088304(x + 111, top, g_item_inventory[index].field02, 2);
            func_00087200(x + 126, top, 0x19);
            func_00088304(x + 135, top, g_item_inventory[index].field03, 2);
        }
    }

    x = window->current[0];
    army_org_panel_reset_scissor();
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06003FE8);
    func_00087200(x + 32, y - 3, 0x2C);
    func_00087200(x + 106, y - 3, 0x2E);
    func_0008bc4c(window, range, 6, -12);
    cursor_x = x - 8;
    cursor_y = ((s16)range->field_00 - range->first) * 16 + y + 8;
    if (g_army_org_workspace[0x1E22]) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFA6);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    step = g_army_org_workspace[0x9A] == 0 ? 1 : 2;
    offset = stock_cursor_offset(step);
    func_00087200(cursor_x + offset, cursor_y, 0x46);
    if (g_army_org_workspace[0x1E22]) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        {
            CombatDrawCommand *cmd = g_display_list_cursor;
            cmd->first = 0xE200001C;
            cmd->second = 0x00504240;
            g_display_list_cursor = cmd + 1;
        }
        palette_offset = D_801EE388[0];
        func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + palette_offset, ARMY_ORG_PANEL_ASSETS->image + 0x8F0,
                      16, 16, 2);
        func_00087200((cursor_x - 4) + offset, cursor_y - 8, 0x3F);
    }
}
