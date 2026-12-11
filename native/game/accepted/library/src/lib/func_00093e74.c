#include "game/army_org_draw_calls.h"
#include "game/army_org_panel_draw.h"
#include "game/character_equipment.h"
#include "game/equipment_data.h"

extern u32 g_player_goth;
extern u8 D_060047A0[], D_060047F0[], D_06000120[], D_060000C0[], D_06000180[];

static inline void load_palette(u32 address)
{
    COMBAT_DRAW_PAIR(0xFD100000, address);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_00093e74(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = *(s16 *)((u8 *)window + page * 2 + 0xE0);
    s32 x, y, slot;
    s32 price;
    u8 class_id;

    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)ARMY_ORG_PANEL_ASSETS->image + 0x948);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    slot = 0;
    price = 0;
    class_id = g_army_org_workspace[0x5E9];
    for (; slot < 4; slot++) {
        u16 equipment = g_army_org_default_equipment_getters[slot](class_id, class_id);
        if (equipment != 0) {
            price += g_equipment_table[equipment].price;
        }
    }
    if (price > g_player_goth) {
        load_palette((u32)D_06000120);
    } else {
        load_palette((u32)D_060000C0);
    }
    func_00088b10(x + 4, y + 38, price, -6);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    func_00087b30(D_06000180, (void *)((u32 *)g_army_org_workspace)[22], 80, 17, 2);
    func_00088304(x + 8, y + 14, *(u16 *)(g_army_org_workspace + 0x1BF6), -2);
    func_00087200(x + 24, y + 14, 0x19);
    func_00088304(x + 33, y + 14, *(u16 *)(g_army_org_workspace + 0x1BF8), -2);
    func_00087200(x + 49, y + 14, 0x19);
    func_00088304(x + 58, y + 14, *(u16 *)(g_army_org_workspace + 0x1BFA), -2);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x300, ARMY_ORG_PANEL_ASSETS->image + 0x27E8, 16, 8, 4);
    army_org_panel_reset_scissor();
    func_000873a0(x, window->current[1] + 28, window->current[2], 0x56);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x320, ARMY_ORG_PANEL_ASSETS->image + 0x2828, 48, 32, 2);
    func_00087200(x + 54, y + 40, 0x1A);
    func_00087200(x + 8, y + 26, 0x23);
}
