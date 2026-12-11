#include "game/army_org_menu_panel.h"

extern u8 D_801EEE70[], D_060000C0[], D_06000120[], D_060047A0[];
extern u32 g_player_goth;
extern s32 army_org_get_class_equipment_set_price(u8 class_id);

typedef struct {
    u8 reserved[0x176];
    u16 stock;
    u16 quantity;
    u16 field_17A;
} EquipmentOrder;

static inline void draw_equipment_order(ArmyOrgWindow *window, EquipmentOrder *state, s32 x, s32 y, s32 quantity)
{
    s32 price = 0;
    u32 image_op = 0xFD500000;
    u32 set_tile = 0xF5500000;
    u32 block_op = 0xF3000000;
    u32 size_op = 0xF2000000;
    u32 legend = (u32)D_060047A0;
    u32 end_word = 0x073FF200;
    u32 render_tile = 0xF5400800;
    u16 stock;
    u32 tile_extent;
    u32 call_list = 0xDE000000;
    u32 load_tile = 0x07000000;
    u32 load_sync = 0xE6000000;
    u32 pipe = 0xE7000000;
    {
        tile_extent = 0x000FC0FC;
        COMBAT_DRAW_PAIR(call_list, legend);
        COMBAT_DRAW_PAIR(image_op, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
        COMBAT_DRAW_PAIR(set_tile, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(block_op, end_word);
        COMBAT_DRAW_PAIR(pipe, 0);
        COMBAT_DRAW_PAIR(render_tile, 0);
        COMBAT_DRAW_PAIR(size_op, tile_extent);
    }
    price = army_org_get_class_equipment_set_price(g_army_org_workspace[0x5E9]);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    func_00087b30(D_06000180, ((void **)g_army_org_workspace)[22], 80, 17, 2);
    func_00087200(x + 61, y + 8, 0x19);
    func_00088304(x + 69, y + 8, state->stock, 2);
    func_00087200(state->field_17A ? x + 47 : x + 54, y + 18, 0x39);
    {
        COMBAT_DRAW_PAIR(call_list, legend);
        COMBAT_DRAW_PAIR(image_op, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
        COMBAT_DRAW_PAIR(set_tile, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(block_op, end_word);
        COMBAT_DRAW_PAIR(pipe, 0);
        COMBAT_DRAW_PAIR(render_tile, 0);
        COMBAT_DRAW_PAIR(size_op, tile_extent);
        stock = state->stock;
    }
    if (quantity > stock ||
        g_player_goth < (u32)(price * state->quantity)) {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_06000120);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(pipe, 0);
    } else {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_060000C0);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, load_tile);
        COMBAT_DRAW_PAIR(load_sync, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(pipe, 0);
    }
    func_00088b10(x + 46, y + 8, quantity, 2);
    func_00088b10(x + 10, y + 34, quantity * price, -7);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, 2);
    func_00087200(x + 86, y + 10, 0x53);
    func_00087200(x + 66, y + 36, 0x1A);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x300, ARMY_ORG_PANEL_ASSETS->image + 0x27E8, 16, 8, 4);
    army_org_panel_reset_scissor();
    func_000873a0(x, window->current[1] + 24, window->current[2], 0x56);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, 2);
    func_00087200(x + 10, y + 22, 0x23);
    draw_menu_cursor(x - 8, y + 8);
}

void func_000994cc(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s32 x, y;
    EquipmentOrder *state;
    s32 quantity;

    if (((ArmyOrgWindow *)((u8 *)window + page * 2))->alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    state = (EquipmentOrder *)g_army_org_workspace;
    quantity = state->quantity;
    func_0004ef34(D_801EEE70, x + 10, y + 4);

    draw_equipment_order(window, state, x, y, quantity);
}
