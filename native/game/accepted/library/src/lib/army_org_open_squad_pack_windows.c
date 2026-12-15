/*
 * Replace the selection window with two animated panels for the pack editor.
 * The left panel shows the squad pack and the right panel shows stock.
 */
#include "game/army_org_window_calls.h"
#include "game/army_org.h"

u8 *army_org_find_window(s32 id);
void army_org_release_window(u8 *w);
void army_org_draw_squad_pack_list(s32 unused, s32 window_address, u8 page);
void army_org_draw_squad_pack_stock_list(s32 unused, s32 window_address, u8 page);
void func_000d79a0(u16 squad) {
    s16 k;
    s32 o;
    army_org_open_animated_window(0x800, 10, army_org_draw_squad_pack_list, 0x1A, 0x14, 0x8A, 0x1C, 0x1A, 0x14, 0x8A, 0x80);
    k = army_org_open_animated_window(0x400, 10, army_org_draw_squad_pack_stock_list, 0x94, 0x14, 0x12C, 0x1C, 0x94, 0x14, 0x12C, 0x80);
    army_org_release_window(army_org_find_window(0));
    o = k * 0x108 + 0x650;
    (g_army_org_workspace + o)[0xE7] = 2;
}
