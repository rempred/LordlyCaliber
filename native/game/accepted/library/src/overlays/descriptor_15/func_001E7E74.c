#include "game/dispatch_view.h"
#include "game/battle_image_strip.h"

extern u8 *D_801BA704, *D_801BA6FC;
extern CombatDrawCommand *D_801BA700;
extern Vtx1F8 *D_801BA6E8, *D_80197178;
extern DispatchMatrix *D_801BA708;
extern CombatDrawCommand D_801869C8[];
void *resource_alloc(u32 size);
u32 os_virtual_to_physical(void *address);

void func_001E7E74(void)
{
    D_801BA704 = resource_alloc(0x25840);
    D_801BA6FC = D_801BA704 + ((0x40 - ((u32)D_801BA704 & 63)) >> 1);
    g_display_list_cursor = D_801BA700 = resource_alloc(0x8000);
    D_80197178 = D_801BA6E8 = resource_alloc(0x4000);
    D_801969B0 = D_801BA708 = resource_alloc(0x4000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDB060000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801869C8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0x300000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0);
    COMBAT_DRAW_PAIR(0xFF10013F, os_virtual_to_physical(D_801BA6FC));
    COMBAT_DRAW_PAIR(0xF7000000, 0x10001);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF64FC3BC, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
