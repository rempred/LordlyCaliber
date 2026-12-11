#include "game/army_org_inventory_menu.h"
#include "game/army_org_menu_panel.h"
#include "game/equipment_data.h"
#include "game/scenario_panel_rect.h"

extern u8 D_060047A0[];

#define SALE_RECT(sync, x0, y0, x1, y1, s, t) { \
    COMBAT_DRAW_PAIR((sync), 0); \
    { \
        CombatDrawCommand *rectangle = g_display_list_cursor++; \
        rectangle->first = COMBAT_DRAW_FIELD(0xe4, 24, 8) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x1)), 12, 12) | \
                           COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y1)), 0, 12); \
        rectangle->second = COMBAT_DRAW_FIELD(0, 24, 3) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x0)), 12, 12) | \
                            COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y0)), 0, 12); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe1, 24, 8), \
            COMBAT_DRAW_FIELD(((s) << 5) - PANEL_CLIP(x0, PANEL_QUARTER(x0), 1 << 10), 16, 16) | \
            COMBAT_DRAW_FIELD(((t) << 5) - PANEL_CLIP(y0, (y0) << 2, 1 << 10), 0, 16)); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xf1, 24, 8), \
            COMBAT_DRAW_FIELD(1 << 10, 16, 16) | COMBAT_DRAW_FIELD(1 << 10, 0, 16)); \
    } \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

typedef struct {
    u8 reserved[0x58];
    void *numbers;
} SaleNumberAssets;

typedef struct {
    u8 reserved[0x1BDA];
    s16 index;
} SaleList;

static inline u16 inventory_entry_price(s32 equipment, u16 entry)
{
    s32 price, id;

    if (equipment) {
        id = g_equipment_inventory[entry].equipment_id;
        price = g_equipment_table[(u16)id].price;
    } else {
        id = g_item_inventory[entry].field00;
        price = ITEM_TABLE[(u16)id].price;
    }
    return price;
}

/* The source price is a table halfword. KMC retains signed division's
 * round-toward-zero adjustment before the shift. */
static inline s32 sale_unit_price(s32 listed_price)
{
    u16 table_price = (u16)listed_price;
    s32 dividend = table_price;

    if (listed_price < 0) {
        dividend = listed_price + 3;
    }
    return dividend >> 2;
}

void func_00098e08(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = *(s16 *)((u8 *)window + page * 2 + 0xE0);
    u32 pipe_sync;
    u32 display_list;
    s32 image_mode;
    u32 end_word;
    u32 render_tile;
    u32 tile_extent;
    s32 quantity_x;
    s32 amount_x;
    s32 x, y;
    u16 entry;
    s32 quantity;
    s32 price;
    s32 unit_price;
    u8 *state;

    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    entry = *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[((SaleList *)g_army_org_workspace)->index];
    price = inventory_entry_price(CATEGORY(g_army_org_workspace) < 7, entry);
    state = g_army_org_workspace;
    quantity = *(u16 *)(state + 0x178);
    unit_price = sale_unit_price(price);
    amount_x = x + 76;
    pipe_sync = 0xE7000000;
    display_list = 0xDE000000;
    image_mode = 2;
    end_word = 0x073FF200;
    render_tile = 0xF5400800;
    tile_extent = 0x000FC0FC;

    COMBAT_DRAW_PAIR(display_list, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, end_word);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(render_tile, 0);
    COMBAT_DRAW_PAIR(0xF2000000, tile_extent);
    func_00088b10(amount_x, y + 10, unit_price * quantity, 7);
    quantity_x = x + 12;
    func_00088b10(quantity_x, y + 10, quantity, 2);
    func_00088b10(x + 38, y + 10, *(u16 *)(state + 0x176), 2);
    COMBAT_DRAW_PAIR(display_list, (u32)D_060047F0);
    func_00087b30(D_06000180, ((SaleNumberAssets *)g_army_org_workspace)->numbers, 80, 17, image_mode);
    func_00087200(x + 28, y + 10, 0x19);
    func_00087200(*(u16 *)(state + 0x17A) ? x + 13 : x + 20, y + 19, 0x39);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, image_mode);
    func_00087200(x + 128, y + 12, 0x1A);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(pipe_sync, 0);
    func_00087200(quantity_x, y - 6, 0x4E);
    func_00087200(amount_x, y - 6, 0x24);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x840, ARMY_ORG_PANEL_ASSETS->image + 0x5AC8, 16, 8, 11);
    SALE_RECT(pipe_sync, x + 64, window->current[1], x + 68, window->current[3], 0, 0);
    if (g_army_org_workspace[0x9A] == 2) {
        draw_menu_cursor(x - 8, y + 10);
    }
}

